// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <platform/linux/storage/BtrfsRepairReport.hpp>

#include <regex>
#include <set>
#include <sstream>
#include <core/Errors.hpp>

namespace btrfsbackup::platform::linux::storage {
namespace {

std::string trim(std::string text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return {};
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

} // namespace

bool single_device_btrfs_superblock(const backup::CommandResult& report) {
    if (report.exit_code != 0 || report.cancelled || report.timed_out)
        return false;
    std::istringstream lines(report.output);
    std::string line;
    bool found = false;
    while (std::getline(lines, line)) {
        line = trim(std::move(line));
        if (!line.starts_with("num_devices"))
            continue;
        if (found || trim(line.substr(11)) != "1")
            return false;
        found = true;
    }
    return found;
}

bool repairable_metadata_backrefs(const backup::CommandResult& report) {
    if (report.exit_code != 1 || report.cancelled || report.timed_out)
        return false;
    const std::regex mismatch{R"(^ref mismatch on \[([0-9]+) ([0-9]+)\] extent item ([0-9]+), found ([0-9]+)$)"};
    const std::regex missing{R"(^tree extent\[([0-9]+), ([0-9]+)\] root ([0-9]+) has no backref item in extent tree$)"};
    const std::regex backpointer{R"(^backpointer mismatch on \[([0-9]+) ([0-9]+)\]$)"};
    const std::regex informational{
        R"(^(\[[1-8]/8\] checking .*|Opening filesystem to check\.\.\.|Checking filesystem on .*|UUID: [0-9a-fA-F-]+|found [0-9]+ bytes used, error\(s\) found|total (csum bytes|tree bytes|fs tree bytes|extent tree bytes): [0-9]+|btree space waste bytes: [0-9]+|file data blocks allocated: [0-9]+|referenced [0-9]+|warning line 4094)$)"
    };
    std::set<std::string> mismatches, missing_refs, backpointers;
    bool final_phase = false, summary = false, extent_error = false;
    std::istringstream lines(report.output);
    std::string line;
    while (std::getline(lines, line)) {
        line = trim(std::move(line));
        if (line.empty())
            continue;
        std::smatch match;
        if (std::regex_match(line, match, mismatch)) {
            try {
                if (std::stoull(match[3]) >= std::stoull(match[4]))
                    return false;
            } catch (...) {
                return false;
            }
            mismatches.insert(match[1].str() + ":" + match[2].str());
        } else if (std::regex_match(line, match, missing)) {
            missing_refs.insert(match[1].str() + ":" + match[2].str());
        } else if (std::regex_match(line, match, backpointer)) {
            backpointers.insert(match[1].str() + ":" + match[2].str());
        } else if (line == "ERROR: errors found in extent allocation tree or chunk allocation") {
            extent_error = true;
        } else if (!std::regex_match(line, informational)) {
            return false;
        }
        final_phase = final_phase || line.starts_with("[8/8] checking ");
        summary = summary || (line.starts_with("found ") && line.ends_with(" bytes used, error(s) found"));
    }
    return final_phase && summary && extent_error && !mismatches.empty() &&
        mismatches == missing_refs && mismatches == backpointers;
}

ProtectedBtrfsRoots protected_btrfs_roots(std::string_view dump) {
    ProtectedBtrfsRoots result;
    std::istringstream lines{std::string(dump)};
    std::string line, key;
    const std::regex item{R"(^item [0-9]+ key \(([^)]+)\).*$)"};
    bool checksum_root = false;
    std::size_t references = 0;
    while (std::getline(lines, line)) {
        line = trim(std::move(line));
        std::smatch match;
        if (std::regex_match(line, match, item)) {
            key.clear();
            const std::string candidate = match[1];
            bool protect = candidate.find(" ROOT_REF ") != std::string::npos ||
                candidate.find(" ROOT_BACKREF ") != std::string::npos;
            if (protect)
                ++references;
            protect = protect || candidate.starts_with("FS_TREE ROOT_ITEM ");
            if (candidate.starts_with("CSUM_TREE ROOT_ITEM ")) {
                protect = true;
                checksum_root = true;
            } else if (candidate.find(" ROOT_ITEM ") != std::string::npos && candidate.front() >= '0' && candidate.front() <= '9') {
                protect = std::stoull(candidate) >= 256;
            }
            if (protect) {
                key = candidate;
                if (!result.emplace(key, "").second)
                    throw ValidationError("duplicate Btrfs root record");
            }
        } else if (line.starts_with("leaf ") || line.starts_with("node ") || line.starts_with("total ")) {
            key.clear();
        } else if (!key.empty() && !line.empty()) {
            result.at(key) += line + '\n';
        }
    }
    if (!checksum_root || references == 0)
        throw ValidationError("incomplete Btrfs snapshot inventory; refusing repair");
    for (const auto& [record, body] : result)
        if (body.empty())
            throw ValidationError("empty Btrfs root record: " + record);
    return result;
}

} // namespace btrfsbackup::platform::linux::storage
