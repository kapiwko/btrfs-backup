// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <platform/linux/storage/BtrfsRepairPreparation.hpp>
#include "support/ValidationTestHelpers.hpp"

int main() {
    const btrfsbackup::backup::MountEntry target{.source = "/dev/mapper/backup", .target = "/mnt/backup", .fstype = "btrfs", .root = "/", .options = "ro", .device_id = "0:42", .filesystem_uuid = "expected"};
    const auto check = [](const std::vector<btrfsbackup::backup::MountEntry>& mounts) {
        return btrfsbackup::platform::linux::storage::repair_target_needs_unmount(mounts, "/mnt/backup", "expected", "0:42");
    };
    test_helpers::expect_true("offline target", !check({}), "offline target would be unmounted");
    test_helpers::expect_true("profile top-level mount", check({target}), "profile mount not recognized");
    for (const auto& field : {"uuid", "fstype"}) {
        auto foreign = target;
        if (std::string_view(field) == "uuid")
            foreign.filesystem_uuid = "foreign";
        if (std::string_view(field) == "fstype")
            foreign.fstype = "ext4";
        test_helpers::expect_validation_error("foreign target rejected", [&] { (void)check({foreign}); }, "unexpected filesystem");
    }
    auto other = target;
    other.target = "/mnt/browse";
    test_helpers::expect_validation_error("other mount rejected before unmount", [&] { (void)check({target, other}); }, "close other");
    other.filesystem_uuid.clear();
    test_helpers::expect_validation_error("unresolved UUID still matches device", [&] { (void)check({target, other}); }, "close other");
    other = target;
    other.root = "/snapshots/home";
    test_helpers::expect_validation_error("subvolume rejected", [&] { (void)check({other}); }, "close other");
    test_helpers::expect_validation_error("stacked mount rejected", [&] { (void)check({target, target}); }, "close other");
    return test_helpers::finish("Btrfs repair preparation tests");
}
