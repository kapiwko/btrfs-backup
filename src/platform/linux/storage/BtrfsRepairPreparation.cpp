// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <platform/linux/storage/BtrfsRepairPreparation.hpp>
#include <core/Errors.hpp>

namespace btrfsbackup::platform::linux::storage {

bool repair_target_needs_unmount(std::span<const backup::MountEntry> mounts, const std::filesystem::path& mountpoint, std::string_view filesystem_uuid, std::string_view device_id) {
    bool mounted = false;
    for (const auto& entry : mounts) {
        const bool matching_device = entry.device_id == device_id;
        const bool matching_uuid = entry.filesystem_uuid == filesystem_uuid;
        if (entry.target == mountpoint && (!matching_uuid || entry.fstype != "btrfs"))
            throw ValidationError("unexpected filesystem at the profile mount");
        if (!matching_uuid && !matching_device)
            continue;
        if (entry.target != mountpoint || entry.root != "/" || mounted)
            throw ValidationError("close other target mounts before repair");
        mounted = true;
    }
    return mounted;
}

} // namespace btrfsbackup::platform::linux::storage
