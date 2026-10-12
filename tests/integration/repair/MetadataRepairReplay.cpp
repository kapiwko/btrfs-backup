// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "MetadataRepairReplay.hpp"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <iostream>
#include <stdexcept>

#include <platform/linux/filesystem/FileIo.hpp>

namespace backup = btrfsbackup::backup;
namespace filesystem = btrfsbackup::platform::linux::filesystem;
using btrfsbackup::platform::linux::storage::ProtectedBtrfsRoots;
using btrfsbackup::platform::linux::storage::RepairTarget;
using btrfsbackup::platform::linux::storage::protected_btrfs_roots;

namespace {
std::string descriptor_path(int fd) {
    return "/proc/self/fd/" + std::to_string(fd);
}

void require_success(const backup::CommandResult& result) {
    if (result.exit_code != 0 || result.timed_out || result.cancelled)
        throw std::runtime_error("replay command failed: " + result.output);
}
} // namespace

MetadataRepairReplay::MetadataRepairReplay(const std::filesystem::path& fixture, const std::filesystem::path& workspace)
    : workspace_(workspace) {
    fixture_.reset(open(fixture.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW));
    struct stat status{};
    if (!fixture_.valid() || fstat(fixture_.get(), &status) || !S_ISREG(status.st_mode))
        throw std::runtime_error("fixture must be a regular metadata image");
    if (mkdir(workspace.c_str(), 0700) != 0)
        throw std::runtime_error("workspace must not already exist");
    original_.reset(open((workspace / "original.img").c_str(), O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600));
    trial_.reset(open((workspace / "trial.img").c_str(), O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600));
    metadata_.reset(open((workspace / "metadata.btrfs-image").c_str(), O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600));
    if (!original_.valid() || !trial_.valid() || !metadata_.valid())
        throw std::runtime_error("cannot create replay files");
    validate_original();
    require_success(command({"btrfs-image", "-r", "-t", "2", descriptor_path(fixture_.get()), path(RepairTarget::Original)}));
}

void MetadataRepairReplay::validate_original() {
    for (const auto fd : {original_.get(), trial_.get(), metadata_.get()}) {
        struct stat status{};
        if (fstat(fd, &status) || !S_ISREG(status.st_mode) || status.st_uid != getuid() || status.st_nlink != 1)
            throw std::runtime_error("replay may only modify its private regular files");
    }
}

std::string MetadataRepairReplay::path(RepairTarget target) const {
    return descriptor_path(target == RepairTarget::Original ? original_.get() : trial_.get());
}

backup::CommandResult MetadataRepairReplay::command(const std::vector<std::string>& args) {
    std::cout << args.front() << " " << args.at(1) << std::endl;
    backup::ControlledCommandOptions options;
    options.timeout = std::chrono::hours(2);
    options.max_output_bytes = 16 * 1024 * 1024;
    options.inherited_fds = {fixture_.get(), original_.get(), trial_.get(), metadata_.get()};
    auto result = runner_.run_controlled(args, options);
    if (result.output.size() >= options.max_output_bytes)
        throw std::runtime_error("truncated replay report");
    return result;
}

backup::CommandResult MetadataRepairReplay::check(RepairTarget target, bool repair) {
    validate_original();
    return command({"btrfs", "check", repair ? "--repair" : "--readonly", path(target)});
}

ProtectedBtrfsRoots MetadataRepairReplay::roots(RepairTarget target) {
    const auto result = command({"btrfs", "inspect-internal", "dump-tree", "-t", "root", path(target)});
    require_success(result);
    return protected_btrfs_roots(result.output);
}

void MetadataRepairReplay::prepare_trial() {
    require_success(command({"btrfs-image", "-w", "-c", "3", "-t", "2", path(RepairTarget::Original), descriptor_path(metadata_.get())}));
    if (fsync(metadata_.get()) != 0)
        throw std::runtime_error("cannot sync replay metadata");
    require_success(command({"btrfs-image", "-r", "-t", "2", descriptor_path(metadata_.get()), path(RepairTarget::Trial)}));
}

void MetadataRepairReplay::record(const std::string& name, const backup::CommandResult& result) {
    filesystem::atomic_write(workspace_ / name, result.output, 0600);
}
