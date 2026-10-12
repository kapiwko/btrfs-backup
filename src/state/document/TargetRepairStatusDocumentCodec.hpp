// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <string>
#include <string_view>
namespace btrfsbackup::state {
namespace document {
struct TargetRepairStatusV1 {
    std::string state = "unknown";
    std::string stage = "idle";
    std::string operation_id;
    std::string updated_at;
    int check_exit_code = -1;
    bool metadata_verified = false;
    bool roots_preserved = false;
};
class TargetRepairStatusDocumentCodec {
  public:
    [[nodiscard]] TargetRepairStatusV1 parse(std::string_view input) const;
    [[nodiscard]] std::string serialize(const TargetRepairStatusV1& value) const;
};
} // namespace document

} // namespace btrfsbackup::state
