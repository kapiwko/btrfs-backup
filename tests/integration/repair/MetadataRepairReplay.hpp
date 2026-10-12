// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <filesystem>

#include <platform/linux/OwnedFileDescriptor.hpp>
#include <platform/linux/process/PosixCommandRunner.hpp>
#include <platform/linux/storage/BtrfsRepairWorkflow.hpp>

// Opt-in incident replay. All writable targets are newly created regular files;
// the private input metadata image is opened read-only and is never repaired.
class MetadataRepairReplay final : public btrfsbackup::platform::linux::storage::IBtrfsRepairOperations {
  public:
    MetadataRepairReplay(const std::filesystem::path& fixture, const std::filesystem::path& workspace);
    void validate_original() override;
    btrfsbackup::backup::CommandResult check(btrfsbackup::platform::linux::storage::RepairTarget target, bool repair) override;
    btrfsbackup::platform::linux::storage::ProtectedBtrfsRoots roots(btrfsbackup::platform::linux::storage::RepairTarget target) override;
    void prepare_trial() override;
    void record(const std::string& name, const btrfsbackup::backup::CommandResult& result) override;

  private:
    btrfsbackup::backup::CommandResult command(const std::vector<std::string>& args);
    std::string path(btrfsbackup::platform::linux::storage::RepairTarget target) const;
    std::filesystem::path workspace_;
    btrfsbackup::platform::linux::OwnedFileDescriptor fixture_, original_, trial_, metadata_;
    btrfsbackup::platform::linux::process::PosixCommandRunner runner_;
};
