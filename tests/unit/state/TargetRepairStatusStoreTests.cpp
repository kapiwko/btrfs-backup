// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include <filesystem>
#include <vector>
#include <config/json/Json.hpp>
#include <state/document/TargetStatusDocumentCodec.hpp>

#include <core/RuntimeTime.hpp>
#include <platform/linux/filesystem/PosixDurableFileOperations.hpp>
#include <state/persistence/FileTargetRepairStatusStore.hpp>

#include "support/TestHelpers.hpp"

namespace fs = std::filesystem;

namespace {

btrfsbackup::config::Profile profile() {
    return {
        btrfsbackup::ProfileId{"default"},
        {
            btrfsbackup::config::LuksUuid{"11111111-2222-3333-4444-555555555555"},
            btrfsbackup::config::BtrfsUuid{"22222222-3333-4444-5555-666666666666"},
            btrfsbackup::config::PartitionUuid{"33333333-4444-5555-6666-777777777777"},
            btrfsbackup::config::MapperName{"backup"},
        },
        {
            btrfsbackup::config::RemoteSnapshotRoot{"/mnt/backup/snapshots"},
            btrfsbackup::config::IncomingRoot{"/mnt/backup/.incoming"},
        },
    };
}

void test_identity_binding_and_private_status() {
    const fs::path root = test_helpers::test_root("target-repair-store", "identity");
    btrfsbackup::platform::linux::filesystem::PosixDurableFileOperations files;
    btrfsbackup::state::FileTargetRepairStatusStore store(root, &files);
    const auto expected = profile();
    btrfsbackup::state::document::TargetRepairStatusV1 report{
        .state = "repaired",
        .stage = "complete",
        .operation_id = "repair-1",
        .updated_at = "2026-10-12T10:00:00Z",
        .check_exit_code = 0,
        .metadata_verified = true,
        .roots_preserved = true,
    };
    store.write(expected, report);
    const auto loaded = store.read_matching(expected);
    test_helpers::expect_true("verified report preserved", loaded && loaded->roots_preserved && loaded->metadata_verified && loaded->operation_id == "repair-1", "verification was lost");
    for (int identity = 0; identity < 4; ++identity) {
        auto changed = expected;
        if (identity == 0)
            changed.target.btrfs_uuid = btrfsbackup::config::BtrfsUuid{"aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee"};
        if (identity == 1)
            changed.target.luks_uuid = btrfsbackup::config::LuksUuid{"aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee"};
        if (identity == 2)
            changed.target.partition_uuid = btrfsbackup::config::PartitionUuid{"aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee"};
        if (identity == 3)
            changed.id = btrfsbackup::ProfileId{"other"};
        test_helpers::expect_true("identity mismatch ignored", !store.read_matching(changed), "repair report leaked across identities");
    }
    const auto path = root / "profiles/default/target-repair.json";
    test_helpers::expect_true("report private", (fs::status(path).permissions() & (fs::perms::group_all | fs::perms::others_all)) == fs::perms::none, "report is publicly readable");
    files.write_atomically(path, "{}", fs::perms::owner_all);
    test_helpers::expect_true("malformed report ignored", !store.read_matching(expected), "invalid report accepted");
    fs::remove_all(root);
}

void test_invalid_verification_is_never_presented_as_success() {
    using btrfsbackup::config::json::Json;
    const btrfsbackup::state::document::TargetRepairStatusDocumentCodec codec;
    const auto valid = Json::parse(codec.serialize({.state = "repaired", .stage = "complete", .operation_id = "repair-1", .updated_at = "2026-10-12T10:00:00Z", .check_exit_code = 0, .metadata_verified = true, .roots_preserved = true}));
    for (const auto& change : std::vector<Json>{
             {{"state", "invented"}},
             {{"stage", "invented"}},
             {{"metadataVerified", false}},
             {{"rootsPreserved", false}},
             {{"checkExitCode", 1}},
             {{"checkExitCode", 1.5}},
             {{"checkExitCode", 4294967296ULL}},
             {{"stage", "repairing"}},
             {{"schemaVersion", 2}},
             {{"updatedAt", "yesterday"}},
             {{"operationId", "../../secret"}},
         }) {
        auto malformed = valid;
        malformed.update(change);
        bool rejected = false;
        try {
            (void)codec.parse(malformed.dump());
        } catch (const std::exception&) {
            rejected = true;
        }
        test_helpers::expect_true("invalid success rejected", rejected, malformed.dump());
        auto parent = Json{{"schemaVersion", 1}, {"profileId", "default"}, {"targetName", "backup"}, {"state", "unlocked"}, {"connected", true}, {"unlocked", true}, {"mounted", false}, {"safeToRemove", false}, {"repair", malformed}};
        const auto decoded = btrfsbackup::state::document::TargetStatusDocumentCodec{}.parse(parent.dump());
        test_helpers::expect_true("optional malformed report ignored", !decoded.repair && decoded.connected, "invalid diagnostic report broke target status");
    }
}
} // namespace

int main() {
    test_identity_binding_and_private_status();
    test_invalid_verification_is_never_presented_as_success();
    return test_helpers::finish("target repair status store tests");
}
