// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <platform/linux/storage/BtrfsRepairSession.hpp>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

#include <chrono>
#include <format>
#include <utility>

#include <core/Errors.hpp>
#include <platform/linux/filesystem/FileIo.hpp>
#include <platform/linux/storage/BlockDeviceMetadata.hpp>
#include <platform/linux/storage/BtrfsRepairPreparation.hpp>
#include <platform/linux/storage/CryptsetupOperations.hpp>
#include <platform/linux/storage/DeviceInfo.hpp>
#include <platform/linux/storage/MountInfo.hpp>

namespace fs = std::filesystem;

namespace btrfsbackup::platform::linux::storage {
namespace {

constexpr std::size_t report_limit = 16 * 1024 * 1024;

std::string fd_path(int descriptor) {
    return "/proc/self/fd/" + std::to_string(descriptor);
}

void require_success(const backup::CommandResult& result, const std::string& operation) {
    if (result.exit_code != 0 || result.cancelled || result.timed_out)
        throw ValidationError(operation + " failed; preserve the recovery workspace");
}

} // namespace

BtrfsRepairSession::BtrfsRepairSession(const btrfsbackup::config::Profile& profile, backup::ICommandRunner& commands, const fs::path& recovery_root, BtrfsRepairSessionOptions options)
    : options_(std::move(options)), profile_(profile), commands_(commands),
      profile_lock_(filesystem::profile_lock_path(filesystem::default_lock_root(), profile.id)),
      target_lock_(filesystem::target_lock_path(filesystem::default_lock_root(), profile.target.luks_uuid)) {
    if (!profile_lock_.try_acquire() || !target_lock_.try_acquire())
        throw ValidationError("profile or backup target is currently in use");
    if (options_.revalidate_profile)
        options_.revalidate_profile();
    device_.reset(::open(mapper_path(profile.target.mapper_name.value()).c_str(), O_RDONLY | O_CLOEXEC));
    if (!device_.valid())
        throw ValidationError("backup mapper must already be unlocked before offline diagnosis");
    if (options_.prepare_target)
        unmount_target();
    validate_original();
    create_workspace(recovery_root);
}

void BtrfsRepairSession::stage(std::string_view name) {
    if (options_.progress)
        options_.progress(name);
}

void BtrfsRepairSession::unmount_target() {
    // Unmount in the host namespace only. A private unmount cannot make a
    // filesystem offline while another namespace still owns a mount.
    struct stat self{}, host{};
    if (stat("/proc/self/ns/mnt", &self) || stat("/proc/1/ns/mnt", &host) || self.st_ino != host.st_ino)
        throw ValidationError("target preparation requires the host mount namespace");
    const auto metadata = LibblkidBlockDeviceMetadataReader{}.read(fd_path(device_.get()));
    if (active_luks_uuid_from_device_mapper(profile_.target.mapper_name.value()) != profile_.target.luks_uuid.value() ||
        metadata.filesystem_type != "btrfs" || metadata.filesystem_uuid != profile_.target.btrfs_uuid.value())
        throw ValidationError("target identity changed before unmount");
    struct stat pinned{};
    if (fstat(device_.get(), &pinned) != 0 || !S_ISBLK(pinned.st_mode))
        throw ValidationError("backup mapper is not a block device");
    const auto device_id = std::format("{}:{}", major(pinned.st_rdev), minor(pinned.st_rdev));
    if (repair_target_needs_unmount(read_mount_table(), profile_.target.mount_point.value(), metadata.filesystem_uuid, device_id))
        unmount_filesystem(profile_.target.mount_point.value());
}

void BtrfsRepairSession::validate_original() {
    if (options_.revalidate_profile)
        options_.revalidate_profile();
    struct stat pinned{}, current{};
    const auto mapper = mapper_path(profile_.target.mapper_name.value());
    if (fstat(device_.get(), &pinned) != 0 || !S_ISBLK(pinned.st_mode) ||
        stat(mapper.c_str(), &current) != 0 || pinned.st_rdev != current.st_rdev)
        throw ValidationError("backup mapper identity changed");
    if (active_luks_uuid_from_device_mapper(profile_.target.mapper_name.value()) != profile_.target.luks_uuid.value())
        throw ValidationError("backup mapper LUKS UUID does not match profile");
    const auto metadata = LibblkidBlockDeviceMetadataReader{}.read(fd_path(device_.get()));
    if (metadata.filesystem_type != "btrfs" || metadata.filesystem_uuid != profile_.target.btrfs_uuid.value())
        throw ValidationError("backup mapper Btrfs UUID does not match profile");
    const std::string device_id = std::format("{}:{}", major(pinned.st_rdev), minor(pinned.st_rdev));
    // Also inspect the host namespace when invoked inside an administrative service.
    for (const auto& mountinfo : {"/proc/self/mountinfo", "/proc/1/mountinfo"}) {
        for (const auto& entry : read_mount_table(mountinfo)) {
            if (entry.device_id == device_id || entry.filesystem_uuid == metadata.filesystem_uuid)
                throw ValidationError("offline repair requires all backup mounts to be unmounted: " + entry.target);
        }
    }
    // A trial image cannot validate a repair that could also write an unlocked
    // sibling device. Only the single-device layout represented by this profile
    // and pinned by our target lock is supported.
    if (!single_device_btrfs_superblock(command({"btrfs", "inspect-internal", "dump-super", fd_path(device_.get())})))
        throw ValidationError("offline repair requires a verified single-device Btrfs filesystem");
}

void BtrfsRepairSession::create_workspace(const fs::path& root) {
    filesystem::ensure_trusted_directory(root, 0700);
    filesystem::TrustedDirectory parent(root);
    const auto stamp = std::chrono::system_clock::now().time_since_epoch().count();
    const std::string name = std::format("{}-{}-{}", profile_.id.value(), getpid(), stamp);
    if (mkdirat(parent.fd(), name.c_str(), 0700) != 0)
        throw ValidationError("cannot create private repair workspace");
    workspace_ = std::make_unique<filesystem::TrustedDirectory>(root / name);
    parent.sync();
}

const fs::path& BtrfsRepairSession::workspace() const {
    return workspace_->path();
}

std::string BtrfsRepairSession::target_path(RepairTarget target) const {
    const int descriptor = target == RepairTarget::Original ? device_.get() : trial_.get();
    if (descriptor < 0)
        throw ValidationError("repair trial is not prepared");
    return fd_path(descriptor);
}

backup::CommandResult BtrfsRepairSession::command(std::vector<std::string> arguments) {
    backup::ControlledCommandOptions options;
    options.timeout = std::chrono::hours(24);
    options.max_output_bytes = report_limit;
    options.inherited_fds = {device_.get()};
    if (workspace_)
        options.inherited_fds.push_back(workspace_->fd());
    if (metadata_.valid())
        options.inherited_fds.push_back(metadata_.get());
    if (trial_.valid())
        options.inherited_fds.push_back(trial_.get());
    const auto result = commands_.run_controlled(arguments, options);
    if (workspace_)
        record(std::format("command-{}.log", ++command_sequence_), result);
    if (result.output.size() >= report_limit)
        throw ValidationError("Btrfs diagnostic output exceeded the limit; refusing to infer success");
    return result;
}

backup::CommandResult BtrfsRepairSession::check(RepairTarget target, bool repair) {
    if (target == RepairTarget::Original)
        validate_original();
    const auto result = command({"btrfs", "check", repair ? "--repair" : "--readonly", target_path(target)});
    if (target == RepairTarget::Original && !repair && options_.checked)
        options_.checked(result.exit_code);
    return result;
}

ProtectedBtrfsRoots BtrfsRepairSession::roots(RepairTarget target) {
    const auto result = command({"btrfs", "inspect-internal", "dump-tree", "-t", "root", target_path(target)});
    record(std::format("roots-{}-{}.log", target == RepairTarget::Original ? "original" : "trial", ++inventory_sequence_), result);
    require_success(result, "snapshot root inventory");
    return protected_btrfs_roots(result.output);
}

void BtrfsRepairSession::prepare_trial() {
    validate_original();
    metadata_.reset(openat(workspace_->fd(), "metadata.btrfs-image", O_RDWR | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600));
    trial_.reset(openat(workspace_->fd(), "trial.img", O_RDWR | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600));
    if (!metadata_.valid() || !trial_.valid())
        throw ValidationError("cannot create metadata backup and trial image");
    const auto saved = command({"btrfs-image", "-w", "-c", "3", "-t", "2", target_path(RepairTarget::Original), fd_path(metadata_.get())});
    record("metadata-backup.log", saved);
    require_success(saved, "metadata backup");
    struct stat status{};
    if (fstat(metadata_.get(), &status) != 0 || status.st_size == 0)
        throw ValidationError("metadata backup is empty");
    sync_evidence();
    const auto restored = command({"btrfs-image", "-r", "-t", "2", fd_path(metadata_.get()), target_path(RepairTarget::Trial)});
    record("metadata-restore.log", restored);
    require_success(restored, "metadata trial restore");
}

void BtrfsRepairSession::sync_evidence() {
    if (fsync(metadata_.get()) != 0)
        throw ValidationError("cannot sync metadata backup; refusing original repair");
    workspace_->sync();
}

void BtrfsRepairSession::record(const std::string& name, const backup::CommandResult& result) {
    const filesystem::SafeFilename filename(name);
    filesystem::atomic_write(workspace_->path() / filename.value(), std::format("exitCode={} timedOut={} cancelled={}\n{}", result.exit_code, result.timed_out, result.cancelled, result.output), 0600);
}

} // namespace btrfsbackup::platform::linux::storage
