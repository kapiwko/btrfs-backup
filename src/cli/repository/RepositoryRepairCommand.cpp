// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <cli/repository/RepositoryRepairCommand.hpp>

#include <ostream>
#include <cstdlib>
#include <chrono>
#include <print>
#include <unistd.h>

#include <core/Errors.hpp>
#include <core/RuntimeTime.hpp>
#include <config/ConfigurationIdentity.hpp>
#include <platform/linux/config/ApplicationConfig.hpp>
#include <platform/linux/filesystem/PosixDurableFileOperations.hpp>
#include <state/persistence/FileTargetRepairStatusStore.hpp>
#include <platform/linux/config/FileProfileRepository.hpp>
#include <platform/linux/process/PosixCommandRunner.hpp>
#include <platform/linux/storage/BtrfsRepairSession.hpp>

namespace btrfsbackup::cli::repository {

int repository_repair(const std::filesystem::path& config_root, const std::vector<std::string>& args, std::ostream& output) {
    std::string profile_id = "default";
    std::filesystem::path recovery_root = "/var/lib/btrfs-backup/recovery";
    bool apply = false;
    bool prepare_target = false;
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--help" || args[i] == "-h") {
            std::println(output, "Usage: btrfs-backupctl repository repair [--profile ID] [--recovery-root PATH] [--prepare-target] [--apply]");
            std::println(output, "Diagnoses an unlocked, unmounted target. --apply tests missing-backreference repair on a metadata image before repairing the target.");
            std::println(output, "--prepare-target unlocks the configured target if needed and unmounts it under exclusive locks before diagnosis.");
            return 0;
        }
        if (args[i] == "--apply") {
            apply = true;
        } else if (args[i] == "--prepare-target") {
            prepare_target = true;
        } else if (args[i] == "--profile" || args[i] == "--recovery-root") {
            const auto& option = args[i];
            if (++i == args.size())
                throw ValidationError(option + " requires a value");
            if (option == "--profile")
                profile_id = args[i];
            else
                recovery_root = args[i];
        } else {
            throw ValidationError("unknown repository repair option: " + args[i]);
        }
    }
    if (geteuid() != 0)
        throw ValidationError("repository repair requires root privileges");
    const auto app_config = platform::linux::config::load_application_config(config_root);
    platform::linux::config::FileProfileRepository profiles(config_root, app_config);
    const auto loaded = profiles.get(ProfileId{profile_id});
    const auto& profile = loaded.profile;
    platform::linux::filesystem::FileLock lease(platform::linux::filesystem::default_lock_root() / "repair" / (profile_id + ".lock"));
    if (!lease.try_acquire())
        throw ValidationError("target maintenance is already running");
    platform::linux::filesystem::PosixDurableFileOperations files;
    state::FileTargetRepairStatusStore statuses(app_config.paths().state_root, &files);
    state::document::TargetRepairStatusV1 status;
    const char* authorized_id = std::getenv(config::authorized_operation_id_environment);
    status.operation_id = authorized_id ? OperationId{authorized_id}.value() : "manual-" + std::to_string(std::chrono::system_clock::now().time_since_epoch().count());
    status.state = "running";
    const auto publish = [&](std::string_view stage) {
        status.stage = stage;
        status.updated_at = format_utc_iso_timestamp(std::chrono::system_clock::now());
        statuses.write(profile, status);
    };
    publish("preparing");
    using platform::linux::storage::RepairOutcome;
    RepairOutcome result;
    try {
        platform::linux::process::PosixCommandRunner commands;
        if (prepare_target && !std::filesystem::exists("/dev/mapper/" + profile.target.mapper_name.value())) {
            backup::ControlledCommandOptions options;
            options.timeout = std::chrono::minutes(10);
            const auto activated = commands.run_controlled({"systemctl", "start", "btrfs-backup-target@" + profile_id + ".service"}, options);
            if (activated.exit_code != 0 || activated.timed_out || activated.cancelled)
                throw ValidationError("target activation failed before diagnosis");
        }
        platform::linux::storage::BtrfsRepairSession session(profile, commands, recovery_root, {
                                                                                                   .prepare_target = prepare_target,
                                                                                                   .revalidate_profile = [&] {
                const auto current = profiles.get(profile.id);
                if (current.generation != loaded.generation || current.fingerprint != loaded.fingerprint)
                    throw ValidationError("profile changed before target maintenance"); },
                                                                                                   .progress = publish,
                                                                                                   .checked = [&](int code) { status.check_exit_code = code >= 0 && code <= 255 ? code : -1; },
                                                                                               });
        std::println(output, "Recovery workspace: {}", session.workspace().string());
        std::println(output, "Checking the offline target. Large repositories can take a long time.");
        output.flush();
        result = platform::linux::storage::BtrfsRepairWorkflow(session).run(apply);
        switch (result) {
        case RepairOutcome::Healthy:
            status.state = "healthy";
            status.check_exit_code = 0;
            status.metadata_verified = true;
            break;
        case RepairOutcome::RepairAvailable:
            status.state = "repair-required";
            status.check_exit_code = 1;
            break;
        case RepairOutcome::UnsupportedDamage:
            status.state = "unsupported";
            break;
        case RepairOutcome::Repaired:
            status.state = "repaired";
            status.check_exit_code = 0;
            status.metadata_verified = true;
            status.roots_preserved = true;
            break;
        }
        publish("complete");
    } catch (...) {
        status.state = "failed";
        status.metadata_verified = false;
        status.roots_preserved = false;
        try {
            publish(status.stage);
        } catch (...) {}
        throw;
    }
    switch (result) {
    case RepairOutcome::Healthy:
        std::println(output, "Filesystem metadata check passed; no repair needed. File data checksums were not checked.");
        return 0;
    case RepairOutcome::RepairAvailable:
        std::println(output, "Missing metadata backreferences detected. No repair performed. Review check-before.log; repeat with --apply to back up metadata and test repair on a local image first.");
        return 1;
    case RepairOutcome::UnsupportedDamage:
        std::println(output, "The check failed or reported unsupported damage. No repair performed; review check-before.log.");
        return 2;
    case RepairOutcome::Repaired:
        std::println(output, "Repair and independent metadata verification passed. Snapshot and checksum root records are unchanged. Target remains unmounted; preserve the recovery workspace.");
        return 0;
    }
    return 2;
}

} // namespace btrfsbackup::cli::repository
