// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "MetadataRepairReplay.hpp"

#include <iostream>

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Usage: metadata-repair-replay PRIVATE_METADATA_IMAGE NEW_WORKSPACE\n";
        return 2;
    }
    try {
        MetadataRepairReplay replay(argv[1], argv[2]);
        using btrfsbackup::platform::linux::storage::BtrfsRepairWorkflow;
        using btrfsbackup::platform::linux::storage::RepairOutcome;
        if (BtrfsRepairWorkflow(replay).run(true) != RepairOutcome::Repaired)
            throw std::runtime_error("fixture did not reproduce the repairable incident");
        std::cout << "PASS: real Btrfs repair, independent checks, and protected roots preserved\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
