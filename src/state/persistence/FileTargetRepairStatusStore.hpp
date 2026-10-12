// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <filesystem>
#include <optional>
#include <config/domain/Profile.hpp>
#include <state/document/BoundedDocumentReader.hpp>
#include <state/document/TargetRepairStatusDocumentCodec.hpp>
#include <state/persistence/PersistentDocumentOperations.hpp>
namespace btrfsbackup::state {
class FileTargetRepairStatusStore {
  public:
    explicit FileTargetRepairStatusStore(std::filesystem::path root, IAtomicDocumentWriter* writer = nullptr);
    void write(const config::Profile& profile, const document::TargetRepairStatusV1& status);
    [[nodiscard]] std::optional<document::TargetRepairStatusV1> read_matching(const config::Profile& profile) const;

  private:
    std::filesystem::path path(const ProfileId& profile) const;
    std::filesystem::path root_;
    IAtomicDocumentWriter* writer_;
    document::BoundedDocumentReader reader_;
};
} // namespace btrfsbackup::state
