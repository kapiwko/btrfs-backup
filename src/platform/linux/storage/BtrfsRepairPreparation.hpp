// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <filesystem>
#include <span>
#include <string_view>
#include <backup/ports/IMountInspector.hpp>

namespace btrfsbackup::platform::linux::storage {

// Return whether the configured top-level mount needs detaching. Refuse the
// entire plan before any unmount if a foreign or additional mount is present.
[[nodiscard]] bool repair_target_needs_unmount(std::span<const backup::MountEntry> mounts, const std::filesystem::path& mountpoint, std::string_view filesystem_uuid, std::string_view device_id);

} // namespace btrfsbackup::platform::linux::storage
