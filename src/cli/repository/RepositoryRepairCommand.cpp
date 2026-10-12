// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <cli/repository/RepositoryRepairCommand.hpp>

#include <ostream>
#include <print>
#include <unistd.h>

#include <core/Errors.hpp>
#include <platform/linux/config/FileProfileRepository.hpp>
#include <platform/linux/process/PosixCommandRunner.hpp>
#include <platform/linux/storage/BtrfsRepairSession.hpp>

namespace btrfsbackup::cli::repository {

int repository_repair(const std::filesystem::path& config_root, const std::vector<std::string>& args, std::ostream& output) {
    std::string profile_id = "default";
    std::filesystem::path recovery_root = "/var/lib/btrfs-backup/recovery";
    bool apply = false;
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--help" || args[i] == "-h") {
            std::println(output, "Usage: btrfs-backupctl repository repair [--profile ID] [--recovery-root PATH] [--apply]");
            std::println(output, "Diagnoses an unlocked, unmounted target. --apply tests missing-backreference repair on a metadata image before repairing the target.");
            return 0;
        }
        if (args[i] == "--apply") {
            apply = true;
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
    platform::linux::config::FileProfileRepository profiles(config_root);
    const auto profile = profiles.get(ProfileId{profile_id}).profile;
    platform::linux::process::PosixCommandRunner commands;
    platform::linux::storage::BtrfsRepairSession session(profile, commands, recovery_root);
    std::println(output, "Recovery workspace: {}", session.workspace().string());
    std::println(output, "Checking the offline target. Large repositories can take a long time.");
    output.flush();
    using platform::linux::storage::RepairOutcome;
    const auto result = platform::linux::storage::BtrfsRepairWorkflow(session).run(apply);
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
