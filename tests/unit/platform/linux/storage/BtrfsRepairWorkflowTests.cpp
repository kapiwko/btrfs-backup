// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

#include <core/Errors.hpp>
#include <platform/linux/storage/BtrfsRepairWorkflow.hpp>
#include "support/TestHelpers.hpp"

namespace backup = btrfsbackup::backup;
using btrfsbackup::ValidationError;
using btrfsbackup::platform::linux::storage::BtrfsRepairWorkflow;
using btrfsbackup::platform::linux::storage::IBtrfsRepairOperations;
using btrfsbackup::platform::linux::storage::ProtectedBtrfsRoots;
using btrfsbackup::platform::linux::storage::RepairOutcome;
using btrfsbackup::platform::linux::storage::RepairTarget;
using btrfsbackup::platform::linux::storage::protected_btrfs_roots;
using btrfsbackup::platform::linux::storage::repairable_metadata_backrefs;
using btrfsbackup::platform::linux::storage::single_device_btrfs_superblock;

namespace {
// Regression from a received snapshot followed by an orphaned staging snapshot:
// the committed snapshot and the orphan share two blocks with missing backrefs.
const std::string damaged = R"([1/8] checking log skipped (none written)
[2/8] checking root items
[3/8] checking extents
ref mismatch on [1474830778368 16384] extent item 1, found 2
tree extent[1474830778368, 16384] root 345 has no backref item in extent tree
backpointer mismatch on [1474830778368 16384]
ref mismatch on [1474839707648 16384] extent item 1, found 2
tree extent[1474839707648, 16384] root 345 has no backref item in extent tree
backpointer mismatch on [1474839707648 16384]
ERROR: errors found in extent allocation tree or chunk allocation
[4/8] checking free space tree
[5/8] checking fs roots
warning line 4094
[6/8] checking only csums items (without verifying data)
[7/8] checking root refs
[8/8] checking quota groups skipped (not enabled on this FS)
Opening filesystem to check...
Checking filesystem on /dev/mapper/test-backup
UUID: 00000000-0000-0000-0000-000000000001
found 1451994914816 bytes used, error(s) found
total csum bytes: 1410087896
total tree bytes: 8064909312
total fs tree bytes: 5809881088
total extent tree bytes: 719339520
btree space waste bytes: 1209211826
file data blocks allocated: 25825897283584
 referenced 2089878880256
)";

const std::string root_dump = R"(leaf 100 items 4
    item 0 key (CSUM_TREE ROOT_ITEM 0) itemoff 100 itemsize 439
        generation 20 bytenr 400 level 2
    item 1 key (346 ROOT_ITEM 1122) itemoff 200 itemsize 439
        generation 1122 root_dirid 256 bytenr 800 refs 1
        uuid preserved-uuid
        received_uuid source-uuid
    item 2 key (346 ROOT_BACKREF 257) itemoff 300 itemsize 41
        root backref key dirid 257 sequence 30 name home-snapshot
    item 3 key (EXTENT_TREE ROOT_ITEM 0) itemoff 400 itemsize 439
        generation 20 bytenr 1600
)";

void expect_throw(const std::string& name, const std::function<void()>& call) {
    try {
        call();
        test_helpers::fail(name, "expected failure");
    } catch (const ValidationError&) {}
}

class FakeRepairOperations final : public IBtrfsRepairOperations {
  public:
    std::vector<std::string> calls;
    std::string fail_at;
    std::string changed_roots_at;
    std::string bad_check_at;
    backup::CommandResult initial{1, damaged};
    int original_checks = 0;
    int validations = 0;
    bool trial_repaired = false;
    bool original_repaired = false;

    void step(const std::string& name) {
        calls.push_back(name);
        if (fail_at == name)
            throw ValidationError("injected failure: " + name);
    }
    void validate_original() override {
        step("validate-" + std::to_string(++validations));
    }
    backup::CommandResult check(RepairTarget target, bool repair) override {
        const auto name = std::string(target == RepairTarget::Original ? "original" : "trial") + (repair ? "-repair" : "-check");
        step(name);
        if (repair) {
            if (target == RepairTarget::Trial)
                trial_repaired = true;
            else
                original_repaired = true;
        }
        if (bad_check_at == name)
            return {1, "check or repair failed"};
        if (target == RepairTarget::Original && !repair && original_checks++ == 0)
            return initial;
        return {0, "no error found"};
    }
    ProtectedBtrfsRoots roots(RepairTarget target) override {
        const std::string phase = target == RepairTarget::Original
            ? (original_repaired ? "original-roots-after" : "original-roots-before")
            : (trial_repaired ? "trial-roots-after" : "trial-roots-before");
        step(phase);
        auto roots = protected_btrfs_roots(root_dump);
        if (phase == changed_roots_at)
            roots.erase("346 ROOT_ITEM 1122");
        return roots;
    }
    void prepare_trial() override {
        step("backup-and-restore");
    }
    void record(const std::string&, const backup::CommandResult&) override {
    }
};

void report_tests() {
    test_helpers::expect_true("single device", single_device_btrfs_superblock({0, "num_devices\t\t1\n"}), "single device layout is supported");
    for (const auto& report : {"num_devices 2\n", "num_devices 1\nnum_devices 1\n", "unreadable superblock"})
        test_helpers::expect_true("unsupported device layout", !single_device_btrfs_superblock({0, report}), "ambiguous and multi-device layouts must be rejected");
    test_helpers::expect_true("incident report", repairable_metadata_backrefs({1, damaged}), "missing-backref incident should be recognized");
    test_helpers::expect_true("timeout", !repairable_metadata_backrefs({1, damaged, false, true}), "timeout is not a diagnosis");
    test_helpers::expect_true("cancelled", !repairable_metadata_backrefs({1, damaged, true}), "cancellation is not a diagnosis");
    test_helpers::expect_true("truncated", !repairable_metadata_backrefs({1, damaged.substr(0, 800)}), "incomplete check must be rejected");
    for (const auto& unknown : {"ERROR: parent transid verify failed", "checksum verify failed", "root 346 inode 1 errors 200", "ERROR: input/output error"})
        test_helpers::expect_true(unknown, !repairable_metadata_backrefs({1, damaged + unknown + "\n"}), "unknown damage must not authorize repair");
    auto data_damage = damaged;
    data_damage.replace(data_damage.find("tree extent"), 4, "data");
    test_helpers::expect_true("data extent", !repairable_metadata_backrefs({1, data_damage}), "data backrefs are out of scope");
    auto excess_refs = damaged;
    excess_refs.replace(excess_refs.find("extent item 1, found 2"), std::string("extent item 1, found 2").size(), "extent item 3, found 2");
    test_helpers::expect_true("excess refs", !repairable_metadata_backrefs({1, excess_refs}), "only missing refs are supported");
}

void workflow_tests() {
    FakeRepairOperations dry;
    test_helpers::expect_true("dry run", BtrfsRepairWorkflow(dry).run(false) == RepairOutcome::RepairAvailable && !dry.original_repaired && !dry.trial_repaired, "diagnosis must not write either filesystem");
    FakeRepairOperations healthy;
    healthy.initial = {0, "no error found"};
    test_helpers::expect_true("healthy", BtrfsRepairWorkflow(healthy).run(true) == RepairOutcome::Healthy && healthy.calls.size() == 2, "healthy filesystem must not be repaired");
    FakeRepairOperations unsupported;
    unsupported.initial.output += "parent transid verify failed\n";
    test_helpers::expect_true("unsupported", BtrfsRepairWorkflow(unsupported).run(true) == RepairOutcome::UnsupportedDamage && !unsupported.original_repaired, "unsupported damage must not be repaired");
    for (const auto& stage : {"validate-1", "backup-and-restore", "validate-2"}) {
        FakeRepairOperations failed;
        failed.fail_at = stage;
        expect_throw(stage, [&] { (void)BtrfsRepairWorkflow(failed).run(true); });
        test_helpers::expect_true(stage, !failed.original_repaired, "precondition failure must preserve original");
    }
    for (const auto& stage : {"trial-repair", "trial-check"}) {
        FakeRepairOperations failed;
        failed.bad_check_at = stage;
        expect_throw(stage, [&] { (void)BtrfsRepairWorkflow(failed).run(true); });
        test_helpers::expect_true(stage, !failed.original_repaired, "trial failure must preserve original");
    }
    for (const auto& stage : {"trial-roots-before", "trial-roots-after"}) {
        FakeRepairOperations failed;
        failed.changed_roots_at = stage;
        expect_throw(stage, [&] { (void)BtrfsRepairWorkflow(failed).run(true); });
        test_helpers::expect_true(stage, !failed.original_repaired, "snapshot change in trial must preserve original");
    }
    FakeRepairOperations success;
    test_helpers::expect_true("successful repair", BtrfsRepairWorkflow(success).run(true) == RepairOutcome::Repaired, "validated trial should allow repair");
    const std::vector<std::string> expected{
        "validate-1",
        "original-check",
        "original-roots-before",
        "backup-and-restore",
        "trial-roots-before",
        "trial-repair",
        "trial-check",
        "trial-roots-after",
        "validate-2",
        "original-roots-before",
        "original-repair",
        "original-check",
        "original-roots-after"
    };
    test_helpers::expect_true("safe order", success.calls == expected, "trial verification and identity revalidation must precede original write");
    FakeRepairOperations changed_after;
    changed_after.changed_roots_at = "original-roots-after";
    expect_throw("post-repair snapshot guard", [&] { (void)BtrfsRepairWorkflow(changed_after).run(true); });
}

} // namespace

int main() {
    report_tests();
    workflow_tests();
    const auto roots = protected_btrfs_roots(root_dump);
    test_helpers::expect_true("protect snapshots and checksums", roots.size() == 3 && roots.contains("CSUM_TREE ROOT_ITEM 0"), "must exclude extent tree but protect data roots");
    expect_throw("incomplete inventory", [] { (void)protected_btrfs_roots("leaf 1 items 0"); });
    expect_throw("duplicate inventory", [] { (void)protected_btrfs_roots(root_dump + root_dump); });
    return test_helpers::finish("Btrfs offline repair regression tests");
}
