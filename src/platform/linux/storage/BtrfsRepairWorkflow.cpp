// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <platform/linux/storage/BtrfsRepairWorkflow.hpp>

#include <core/Errors.hpp>

namespace btrfsbackup::platform::linux::storage {
namespace {

bool succeeded(const backup::CommandResult& result) {
    return result.exit_code == 0 && !result.cancelled && !result.timed_out;
}

} // namespace

BtrfsRepairWorkflow::BtrfsRepairWorkflow(IBtrfsRepairOperations& operations) : operations_(operations) {
}

void BtrfsRepairWorkflow::require_clean(RepairTarget target, const std::string& report_name) {
    const auto result = operations_.check(target, false);
    operations_.record(report_name, result);
    if (!succeeded(result))
        throw ValidationError("Btrfs verification failed; see " + report_name + "; target remains offline");
}

void BtrfsRepairWorkflow::require_roots(RepairTarget target, const ProtectedBtrfsRoots& expected) {
    if (operations_.roots(target) != expected)
        throw ValidationError("Btrfs repair changed snapshot or checksum roots; refusing further operations");
}

RepairOutcome BtrfsRepairWorkflow::run(bool apply) {
    operations_.stage("checking");
    operations_.validate_original();
    const auto diagnosis = operations_.check(RepairTarget::Original, false);
    operations_.record("check-before.log", diagnosis);
    if (succeeded(diagnosis))
        return RepairOutcome::Healthy;
    if (!repairable_metadata_backrefs(diagnosis))
        return RepairOutcome::UnsupportedDamage;
    if (!apply)
        return RepairOutcome::RepairAvailable;

    const auto before = operations_.roots(RepairTarget::Original);
    operations_.stage("saving-metadata");
    operations_.prepare_trial();
    require_roots(RepairTarget::Trial, before);
    operations_.stage("trial-repair");
    const auto trial = operations_.check(RepairTarget::Trial, true);
    operations_.record("repair-trial.log", trial);
    if (!succeeded(trial))
        throw ValidationError("trial repair failed; original filesystem was not modified");
    operations_.stage("trial-verification");
    require_clean(RepairTarget::Trial, "check-trial-after.log");
    require_roots(RepairTarget::Trial, before);

    operations_.validate_original();
    require_roots(RepairTarget::Original, before);
    operations_.stage("repairing");
    const auto repaired = operations_.check(RepairTarget::Original, true);
    operations_.record("repair-original.log", repaired);
    if (!succeeded(repaired))
        throw ValidationError("Btrfs repair did not complete; keep the target offline and preserve the recovery workspace");
    operations_.stage("verifying");
    require_clean(RepairTarget::Original, "check-after.log");
    require_roots(RepairTarget::Original, before);
    return RepairOutcome::Repaired;
}

} // namespace btrfsbackup::platform::linux::storage
