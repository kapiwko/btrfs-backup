// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <filesystem>
#include <memory>
#include <functional>

#include <backup/ports/ICommandRunner.hpp>
#include <config/domain/Profile.hpp>
#include <platform/linux/OwnedFileDescriptor.hpp>
#include <platform/linux/filesystem/FileLock.hpp>
#include <platform/linux/filesystem/TrustedDirectory.hpp>
#include <platform/linux/storage/BtrfsRepairWorkflow.hpp>

namespace btrfsbackup::platform::linux::storage {

struct BtrfsRepairSessionOptions {
    bool prepare_target = false;
    std::function<void()> revalidate_profile;
    std::function<void(std::string_view)> progress;
    std::function<void(int)> checked;
};

// Pins the configured mapper and serializes against backup, browse and eject.
// May unmount the verified profile mount when explicitly requested. Never formats,
// deletes subvolumes or modifies LUKS configuration.
class BtrfsRepairSession final : public IBtrfsRepairOperations {
  public:
    BtrfsRepairSession(const btrfsbackup::config::Profile& profile, backup::ICommandRunner& commands, const std::filesystem::path& recovery_root, BtrfsRepairSessionOptions options = {});
    void stage(std::string_view name) override;
    void validate_original() override;
    backup::CommandResult check(RepairTarget target, bool repair) override;
    ProtectedBtrfsRoots roots(RepairTarget target) override;
    void prepare_trial() override;
    void record(const std::string& name, const backup::CommandResult& result) override;
    [[nodiscard]] const std::filesystem::path& workspace() const;

  private:
    backup::CommandResult command(std::vector<std::string> arguments);
    [[nodiscard]] std::string target_path(RepairTarget target) const;
    void create_workspace(const std::filesystem::path& root);
    void sync_evidence();
    void unmount_target();
    BtrfsRepairSessionOptions options_;

    std::size_t inventory_sequence_ = 0;
    std::size_t command_sequence_ = 0;
    const btrfsbackup::config::Profile& profile_;
    backup::ICommandRunner& commands_;
    filesystem::FileLock profile_lock_;
    filesystem::FileLock target_lock_;
    OwnedFileDescriptor device_;
    OwnedFileDescriptor metadata_;
    OwnedFileDescriptor trial_;
    std::unique_ptr<filesystem::TrustedDirectory> workspace_;
};

} // namespace btrfsbackup::platform::linux::storage
