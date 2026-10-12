# SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
# SPDX-License-Identifier: GPL-3.0-or-later

foreach(variable IN ITEMS BACKUPCTL BACKUP SOURCE_DIR TEST_ROOT)
    if(NOT DEFINED ${variable} OR "${${variable}}" STREQUAL "")
        message(FATAL_ERROR "${variable} is required")
    endif()
endforeach()

function(capture_help output_file)
    execute_process(
        COMMAND "${BACKUPCTL}" ${ARGN}
        RESULT_VARIABLE result
        OUTPUT_FILE "${output_file}"
        ERROR_VARIABLE error
    )
    if(NOT result EQUAL 0)
        string(JOIN " " arguments ${ARGN})
        message(FATAL_ERROR "btrfs-backupctl ${arguments} failed: ${error}")
    endif()
endfunction()

function(assert_contains path expected)
    file(READ "${path}" contents)
    string(FIND "${contents}" "${expected}" position)
    if(position EQUAL -1)
        message(FATAL_ERROR "Missing '${expected}' in ${path}")
    endif()
endfunction()

function(assert_not_contains path unexpected)
    file(READ "${path}" contents)
    string(FIND "${contents}" "${unexpected}" position)
    if(NOT position EQUAL -1)
        message(FATAL_ERROR "Unexpected '${unexpected}' in ${path}")
    endif()
endfunction()

function(assert_command_rejected)
    execute_process(
        COMMAND "${BACKUPCTL}" ${ARGN}
        RESULT_VARIABLE result
        OUTPUT_QUIET
        ERROR_QUIET
    )
    if(result EQUAL 0)
        string(JOIN " " arguments ${ARGN})
        message(FATAL_ERROR "Removed or unknown command is still accepted: ${arguments}")
    endif()
endfunction()

set(output "${TEST_ROOT}/command-surface")
file(REMOVE_RECURSE "${output}")
file(MAKE_DIRECTORY "${output}")

capture_help("${output}/root.txt" --help)
capture_help("${output}/profile.txt" profile --help)
capture_help("${output}/status.txt" status --help)
capture_help("${output}/repair.txt" repository repair --help)
assert_contains("${output}/repair.txt" "--apply")
assert_contains("${output}/repair.txt" "--recovery-root")
assert_command_rejected(repository repair --unknown)
assert_command_rejected(repository repair --profile)

file(READ "${SOURCE_DIR}/VERSION" expected_version)
string(STRIP "${expected_version}" expected_version)
execute_process(COMMAND "${BACKUPCTL}" --version OUTPUT_VARIABLE backupctl_version RESULT_VARIABLE backupctl_result)
execute_process(COMMAND "${BACKUP}" --version OUTPUT_VARIABLE backup_version RESULT_VARIABLE backup_result)
if(NOT backupctl_result EQUAL 0 OR NOT backup_result EQUAL 0)
    message(FATAL_ERROR "Version commands failed")
endif()
if(NOT backupctl_version STREQUAL "btrfs-backupctl ${expected_version}\n")
    message(FATAL_ERROR "Unexpected btrfs-backupctl version: ${backupctl_version}")
endif()
if(NOT backup_version STREQUAL "btrfs-backup ${expected_version}\n")
    message(FATAL_ERROR "Unexpected btrfs-backup version: ${backup_version}")
endif()

assert_not_contains("${output}/root.txt" "state COMMAND")
assert_not_contains("${output}/profile.txt" "sources --file")
assert_contains("${output}/profile.txt" "regenerate --all")
assert_not_contains("${output}/status.txt" "write [OPTIONS]")
assert_not_contains("${output}/status.txt" "--json")
assert_contains(
    "${SOURCE_DIR}/docs/packaging-scriptlets.md"
    "btrfs-backupctl profile regenerate --all"
)
set(stale_texts)
string(CONCAT stale_text "freshly reviewed " "v4")
list(APPEND stale_texts "${stale_text}")
string(CONCAT stale_text "canonical " "v4 profiles")
list(APPEND stale_texts "${stale_text}")
string(CONCAT stale_text "installed ALPM " "hook")
list(APPEND stale_texts "${stale_text}")
string(CONCAT stale_text "GPL-0" ".3-or-later")
list(APPEND stale_texts "${stale_text}")
string(CONCAT stale_text "4.0 release " "validation")
list(APPEND stale_texts "${stale_text}")
foreach(stale_text IN LISTS stale_texts)
    foreach(document IN ITEMS README.md docs/packaging-scriptlets.md docs/testing.md ROADMAP.md)
        assert_not_contains("${SOURCE_DIR}/${document}" "${stale_text}")
    endforeach()
endforeach()

assert_command_rejected(state --help)
assert_command_rejected(profile sources --help)
assert_command_rejected(profile migrate --help)
assert_command_rejected(profile export-v4 --help)
assert_command_rejected(upgrade preflight)
assert_command_rejected(status write --help)
