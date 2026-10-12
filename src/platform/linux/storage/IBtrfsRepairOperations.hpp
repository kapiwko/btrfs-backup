// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <platform/linux/storage/BtrfsRepairReport.hpp>

namespace btrfsbackup::platform::linux::storage {

enum class RepairTarget { Original,
                          Trial };

class IBtrfsRepairOperations {
  public:
    virtual ~IBtrfsRepairOperations() = default;
    virtual void stage(std::string_view) {
    }
    virtual void validate_original() = 0;
    virtual backup::CommandResult check(RepairTarget target, bool repair) = 0;
    virtual ProtectedBtrfsRoots roots(RepairTarget target) = 0;
    virtual void prepare_trial() = 0;
    virtual void record(const std::string& name, const backup::CommandResult& result) = 0;
};

} // namespace btrfsbackup::platform::linux::storage
