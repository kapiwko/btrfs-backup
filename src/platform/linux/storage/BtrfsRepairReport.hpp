// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <map>
#include <string>
#include <string_view>
#include <backup/ports/Process.hpp>

namespace btrfsbackup::platform::linux::storage {

using ProtectedBtrfsRoots = std::map<std::string, std::string>;

// Deliberately limited to complete btrfs-check reports about missing metadata
// backreferences. Unknown diagnostics must never authorize an original write.
[[nodiscard]] bool repairable_metadata_backrefs(const backup::CommandResult& report);
[[nodiscard]] bool single_device_btrfs_superblock(const backup::CommandResult& report);
[[nodiscard]] ProtectedBtrfsRoots protected_btrfs_roots(std::string_view dump);

} // namespace btrfsbackup::platform::linux::storage
