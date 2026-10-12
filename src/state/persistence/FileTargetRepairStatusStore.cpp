// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <state/persistence/FileTargetRepairStatusStore.hpp>

#include <utility>

#include <config/json/JsonIo.hpp>
#include <core/Errors.hpp>

namespace btrfsbackup::state {
FileTargetRepairStatusStore::FileTargetRepairStatusStore(std::filesystem::path root, IAtomicDocumentWriter* writer)
    : root_(std::move(root)), writer_(writer) {
}

std::filesystem::path FileTargetRepairStatusStore::path(const ProfileId& profile) const {
    return root_ / "profiles" / profile.value() / "target-repair.json";
}

void FileTargetRepairStatusStore::write(const config::Profile& profile, const document::TargetRepairStatusV1& status) {
    if (!writer_)
        throw ValidationError("repair status store is read-only");
    const auto destination = path(profile.id);
    const auto payload = document::TargetRepairStatusDocumentCodec{}.serialize(status);
    writer_->ensure_directory(destination.parent_path(), std::filesystem::perms::owner_all);
    writer_->write_atomically(destination, config::json::dump_json({{"schemaVersion", 1}, {"profileId", profile.id.value()}, {"luksUuid", profile.target.luks_uuid.value()}, {"btrfsUuid", profile.target.btrfs_uuid.value()}, {"partitionUuid", profile.target.partition_uuid.value()}, {"repair", config::json::Json::parse(payload)}}), std::filesystem::perms::owner_read | std::filesystem::perms::owner_write);
}

std::optional<document::TargetRepairStatusV1> FileTargetRepairStatusStore::read_matching(const config::Profile& profile) const {
    try {
        const auto doc = config::json::Json::parse(reader_.read(path(profile.id), 16384));
        if (doc.at("schemaVersion") != 1 || doc.at("profileId") != profile.id.value() ||
            doc.at("luksUuid") != profile.target.luks_uuid.value() || doc.at("btrfsUuid") != profile.target.btrfs_uuid.value() ||
            doc.at("partitionUuid") != profile.target.partition_uuid.value())
            return std::nullopt;
        return document::TargetRepairStatusDocumentCodec{}.parse(doc.at("repair").dump());
    } catch (const std::exception&) {
        return std::nullopt;
    }
}
} // namespace btrfsbackup::state
