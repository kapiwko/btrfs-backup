# SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
#
# SPDX-License-Identifier: GPL-3.0-or-later

function(add_btrfsbackup_test target source test_name)
    add_executable(${target} ${source})
    target_include_directories(${target} PRIVATE ${PROJECT_SOURCE_DIR}/tests)
    target_link_libraries(${target} PRIVATE ${ARGN})
    add_test(NAME ${test_name} COMMAND ${target})
endfunction()

if(BTRFSBACKUP_ARCHITECTURE_TESTS)
include(architecture/public_link_interface_tests.cmake)
include(architecture/model_dependency_tests.cmake)
include(architecture/public_header_compile_tests.cmake)
include(architecture/unique_public_header_owner_tests.cmake)

assert_unique_header_ownership()

assert_model_dependencies(btrfsbackup-config-domain btrfsbackup-core)
assert_model_dependencies(
    btrfsbackup-backup-model
    btrfsbackup-config-domain
    btrfsbackup-core
)
assert_model_dependencies(btrfsbackup-state-model btrfsbackup-core)
assert_model_dependencies(btrfsbackup-transfer btrfsbackup-core)
if(BUILD_SYSTEM_MANAGER)
    assert_model_dependencies(btrfsbackup-provisioning btrfsbackup-core)
endif()

assert_public_link_interface(btrfsbackup-core)
assert_public_link_interface(btrfsbackup-manager-protocol)
assert_public_link_interface(btrfsbackup-config-domain btrfsbackup-core)
assert_public_link_interface(
    btrfsbackup-config-json
    btrfsbackup-config-domain
    nlohmann_json::nlohmann_json
)
assert_public_link_interface(btrfsbackup-config-wizard btrfsbackup-config-domain)
assert_public_link_interface(
    btrfsbackup-config-ports
    btrfsbackup-config-domain
)
assert_public_link_interface(btrfsbackup-config btrfsbackup-config-domain)
assert_public_link_interface(
    btrfsbackup-platform-linux-config
    btrfsbackup-config
    btrfsbackup-config-ports
)
assert_public_link_interface(
    btrfsbackup-backup-model
    btrfsbackup-config-domain
)
assert_public_link_interface(btrfsbackup-transfer btrfsbackup-core)
assert_public_link_interface(
    btrfsbackup-restore
    btrfsbackup-core
)
assert_public_link_interface(
    btrfsbackup-backup-ports
    btrfsbackup-backup-model
    btrfsbackup-transfer
)
assert_public_link_interface(
    btrfsbackup-backup-testing
    btrfsbackup-backup-ports
)
assert_public_link_interface(
    btrfsbackup-backup-planning
    btrfsbackup-backup-ports
)
assert_public_link_interface(
    btrfsbackup-backup-execution
    btrfsbackup-backup-ports
)
assert_public_link_interface(
    btrfsbackup-backup
    btrfsbackup-backup-execution
    btrfsbackup-config-ports
)
assert_public_link_interface(btrfsbackup-state-persistence-ports)
assert_public_link_interface(btrfsbackup-state-model btrfsbackup-core)
assert_public_link_interface(
    btrfsbackup-status-documents
    btrfsbackup-state-model
)
assert_public_link_interface(
    btrfsbackup-state
    btrfsbackup-backup-ports
    btrfsbackup-config-json
    btrfsbackup-state-persistence-ports
    btrfsbackup-status-documents
)
assert_public_link_interface(
    btrfsbackup-platform-linux-base
)
assert_public_link_interface(
    btrfsbackup-platform-linux-process
    btrfsbackup-backup-ports
)
assert_public_link_interface(
    btrfsbackup-platform-linux-restore
    btrfsbackup-restore
)
assert_public_link_interface(
    btrfsbackup-platform-linux-filesystem
    btrfsbackup-backup-ports
    btrfsbackup-platform-linux-base
    btrfsbackup-state-persistence-ports
)
assert_public_link_interface(
    btrfsbackup-platform-linux-storage
    btrfsbackup-backup-ports
    btrfsbackup-platform-linux-filesystem
)
if(BUILD_SYSTEM_MANAGER)
    assert_public_link_interface(
        btrfsbackup-provisioning
    )
    assert_public_link_interface(
        btrfsbackup-platform-linux-provisioning
        btrfsbackup-provisioning
    )
endif()
assert_public_link_interface(
    btrfsbackup-platform-linux-transfer
    btrfsbackup-platform-linux-base
    btrfsbackup-platform-linux-process
)
assert_public_link_interface(
    btrfsbackup-platform-linux-systemd
    btrfsbackup-backup-ports
    btrfsbackup-config-ports
)
set(platform_linux_public_targets
    btrfsbackup-platform-linux-base
    btrfsbackup-platform-linux-filesystem
    btrfsbackup-platform-linux-process
    btrfsbackup-platform-linux-restore
    btrfsbackup-platform-linux-storage
    btrfsbackup-platform-linux-systemd
    btrfsbackup-platform-linux-transfer
)
if(BUILD_SYSTEM_MANAGER)
    list(APPEND platform_linux_public_targets btrfsbackup-platform-linux-provisioning)
endif()
assert_public_link_interface(
    btrfsbackup-platform-linux
    ${platform_linux_public_targets}
)
assert_public_link_interface(
    btrfsbackup-cli
    btrfsbackup-backup
)
if(BUILD_SYSTEM_MANAGER)
    assert_public_link_interface(
        btrfsbackup-daemon-core
        btrfsbackup-manager-protocol
        btrfsbackup-status-documents
    )
    assert_public_link_interface(
        btrfsbackup-daemon-query
        btrfsbackup-backup-ports
        btrfsbackup-daemon-core
    )
    assert_public_link_interface(
        btrfsbackup-daemon-control
        btrfsbackup-config-json
        btrfsbackup-daemon-core
        btrfsbackup-provisioning
        btrfsbackup-platform-linux-base
    )
    assert_public_link_interface(
        btrfsbackup-daemon-system-control
        btrfsbackup-config-ports
        btrfsbackup-daemon-control
        btrfsbackup-platform-linux-filesystem
    )
    assert_public_link_interface(
        btrfsbackup-daemon-dbus
        btrfsbackup-daemon-control
        btrfsbackup-daemon-query
    )
endif()

set(architecture_targets
    btrfsbackup-backup
    btrfsbackup-backup-execution
    btrfsbackup-backup-model
    btrfsbackup-backup-planning
    btrfsbackup-backup-ports
    btrfsbackup-backup-testing
    btrfsbackup-cli
    btrfsbackup-config
    btrfsbackup-config-domain
    btrfsbackup-config-json
    btrfsbackup-config-ports
    btrfsbackup-config-wizard
    btrfsbackup-core
    btrfsbackup-manager-protocol
    btrfsbackup-restore
    btrfsbackup-platform-linux
    btrfsbackup-platform-linux-base
    btrfsbackup-platform-linux-config
    btrfsbackup-platform-linux-filesystem
    btrfsbackup-platform-linux-process
    btrfsbackup-platform-linux-restore
    btrfsbackup-platform-linux-storage
    btrfsbackup-platform-linux-systemd
    btrfsbackup-platform-linux-transfer
    btrfsbackup-state
    btrfsbackup-state-model
    btrfsbackup-state-persistence-ports
    btrfsbackup-status-documents
    btrfsbackup-transfer
)
if(BUILD_SYSTEM_MANAGER)
    list(APPEND architecture_targets
        btrfsbackup-daemon-control
        btrfsbackup-daemon-core
        btrfsbackup-daemon-dbus
        btrfsbackup-provisioning
        btrfsbackup-daemon-query
        btrfsbackup-daemon-system-control
        btrfsbackup-platform-linux-provisioning
    )
endif()
add_public_header_architecture_tests(${architecture_targets})

add_test(
    NAME dependency-direction
    COMMAND ${CMAKE_COMMAND}
        -DPROJECT_SOURCE_DIR=${PROJECT_SOURCE_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/architecture/dependency_direction_tests.cmake
)

add_test(
    NAME namespace-layout
    COMMAND ${CMAKE_COMMAND}
        -DPROJECT_SOURCE_DIR=${PROJECT_SOURCE_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/architecture/namespace_layout_tests.cmake
)

add_test(
    NAME cpp-filename-convention
    COMMAND ${CMAKE_COMMAND}
        -DPROJECT_SOURCE_DIR=${PROJECT_SOURCE_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/architecture/cpp_filename_tests.cmake
)

add_test(
    NAME cpp-readability-convention
    COMMAND ${CMAKE_COMMAND}
        -DPROJECT_SOURCE_DIR=${PROJECT_SOURCE_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/architecture/cpp_readability_tests.cmake
)

add_test(
    NAME cpp-special-member-convention
    COMMAND ${CMAKE_COMMAND}
        -DPROJECT_SOURCE_DIR=${PROJECT_SOURCE_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/architecture/cpp_special_member_tests.cmake
)

add_test(
    NAME ad-hoc-compilation
    COMMAND ${CMAKE_COMMAND}
        -DPROJECT_SOURCE_DIR=${PROJECT_SOURCE_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/architecture/ad_hoc_compilation_tests.cmake
)

add_test(
    NAME build-side-channel-convention
    COMMAND ${CMAKE_COMMAND}
        -DPROJECT_SOURCE_DIR=${PROJECT_SOURCE_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/architecture/build_side_channel_tests.cmake
)

add_test(
    NAME github-actions-version-consistency
    COMMAND ${CMAKE_COMMAND}
        -DPROJECT_SOURCE_DIR=${PROJECT_SOURCE_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/architecture/github_actions_tests.cmake
)

add_test(
    NAME local-lifecycle-type-convention
    COMMAND ${CMAKE_COMMAND}
        -DPROJECT_SOURCE_DIR=${PROJECT_SOURCE_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/architecture/local_lifecycle_type_tests.cmake
)

add_test(
    NAME config-domain-boundary
    COMMAND
        ${CMAKE_COMMAND}
        -DPROJECT_SOURCE_DIR=${PROJECT_SOURCE_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/architecture/config_domain_tests.cmake
)
add_test(
    NAME manager-dbus-contract
    COMMAND
        ${CMAKE_COMMAND}
        -DPROJECT_SOURCE_DIR=${PROJECT_SOURCE_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/architecture/manager_dbus_contract_tests.cmake
)
set_tests_properties(
    dependency-direction
    namespace-layout
    cpp-filename-convention
    cpp-readability-convention
    cpp-special-member-convention
    ad-hoc-compilation
    build-side-channel-convention
    github-actions-version-consistency
    local-lifecycle-type-convention
    config-domain-boundary
    manager-dbus-contract
    PROPERTIES LABELS architecture
)
endif()

add_subdirectory(unit/backup)
add_subdirectory(unit/config)
add_subdirectory(unit/core)
add_subdirectory(unit/restore)
add_subdirectory(unit/state)
add_subdirectory(unit/platform)
add_subdirectory(unit/cli)
if(BUILD_SYSTEM_MANAGER)
    add_subdirectory(unit/provisioning)
    add_subdirectory(unit/daemon)
endif()
add_subdirectory(integration)
