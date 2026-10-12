// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <state/document/TargetRepairStatusDocumentCodec.hpp>

#include <algorithm>
#include <array>

#include <config/json/JsonIo.hpp>
#include <core/Errors.hpp>
#include <core/Identifiers.hpp>
#include <core/RuntimeTime.hpp>

namespace btrfsbackup::state {
namespace document {
namespace {

void validate(const TargetRepairStatusV1& value) {
    constexpr std::array states{"unknown", "running", "healthy", "repair-required", "unsupported", "repaired", "failed", "interrupted"};
    constexpr std::array stages{"idle", "preparing", "checking", "saving-metadata", "trial-repair", "trial-verification", "repairing", "verifying", "complete"};
    if (std::ranges::find(states, value.state) == states.end() || std::ranges::find(stages, value.stage) == stages.end() ||
        value.check_exit_code < -1 || value.check_exit_code > 255 ||
        (!value.updated_at.empty() && !parse_utc_timestamp(value.updated_at)))
        throw ValidationError("invalid repair status");
    if (!value.operation_id.empty())
        (void)OperationId{value.operation_id};
    if (value.metadata_verified && value.state != "healthy" && value.state != "repaired")
        throw ValidationError("inconsistent repair verification");
    if ((value.state == "healthy" || value.state == "repaired") && (!value.metadata_verified || value.check_exit_code != 0 || value.stage != "complete"))
        throw ValidationError("successful repair status lacks verification");
    if (value.state == "repaired" && !value.roots_preserved)
        throw ValidationError("repaired status lacks root verification");
    if (value.roots_preserved && value.state != "repaired")
        throw ValidationError("inconsistent repair root verification");
}
} // namespace

TargetRepairStatusV1 TargetRepairStatusDocumentCodec::parse(std::string_view input) const {
    const auto doc = config::json::Json::parse(input);
    if (doc.at("schemaVersion") != 1)
        throw ValidationError("unsupported repair status schema");
    if (!doc.at("checkExitCode").is_number_integer() || doc.at("checkExitCode") < -1 || doc.at("checkExitCode") > 255)
        throw ValidationError("invalid check exit code");
    TargetRepairStatusV1 result{
        .state = doc.at("state").get<std::string>(),
        .stage = doc.at("stage").get<std::string>(),
        .operation_id = doc.at("operationId").get<std::string>(),
        .updated_at = doc.at("updatedAt").get<std::string>(),
        .check_exit_code = doc.at("checkExitCode").get<int>(),
        .metadata_verified = doc.at("metadataVerified").get<bool>(),
        .roots_preserved = doc.at("rootsPreserved").get<bool>()
    };
    validate(result);
    return result;
}

std::string TargetRepairStatusDocumentCodec::serialize(const TargetRepairStatusV1& value) const {
    validate(value);
    return config::json::dump_json({{"schemaVersion", 1}, {"state", value.state}, {"stage", value.stage}, {"operationId", value.operation_id}, {"updatedAt", value.updated_at}, {"checkExitCode", value.check_exit_code}, {"metadataVerified", value.metadata_verified}, {"rootsPreserved", value.roots_preserved}});
}
} // namespace document

} // namespace btrfsbackup::state
