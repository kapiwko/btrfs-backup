// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <platform/linux/storage/IBtrfsRepairOperations.hpp>

namespace btrfsbackup::platform::linux::storage {

enum class RepairOutcome { Healthy,
                           RepairAvailable,
                           UnsupportedDamage,
                           Repaired };

class BtrfsRepairWorkflow {
  public:
    explicit BtrfsRepairWorkflow(IBtrfsRepairOperations& operations);
    [[nodiscard]] RepairOutcome run(bool apply);

  private:
    void require_clean(RepairTarget target, const std::string& report_name);
    void require_roots(RepairTarget target, const ProtectedBtrfsRoots& expected);
    IBtrfsRepairOperations& operations_;
};

} // namespace btrfsbackup::platform::linux::storage
