# SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
#
# SPDX-License-Identifier: GPL-3.0-or-later

find_package(ECM REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
set(QT_DEFAULT_MAJOR_VERSION 6)
set(CMAKE_AUTOMOC ON)

include(KDECompilerSettings NO_POLICY_SCOPE)
set(KDE_INSTALL_BINDIR "${CMAKE_INSTALL_BINDIR}")
set(KDE_INSTALL_APPDIR "${CMAKE_INSTALL_DATADIR}/applications")
set(KDE_INSTALL_DATADIR "${CMAKE_INSTALL_DATADIR}")
set(KDE_INSTALL_LOCALEDIR "${CMAKE_INSTALL_DATADIR}/locale")

find_package(Qt6 REQUIRED COMPONENTS Core DBus Gui Qml Quick Widgets)
find_package(KF6 REQUIRED COMPONENTS Config CoreAddons I18n JobWidgets KCMUtils Notifications Package KIO Runner Service WidgetsAddons)
find_package(Plasma REQUIRED)
if(COMMAND qt_policy)
    qt_policy(SET QTP0001 NEW)
    qt_policy(SET QTP0004 NEW)
endif()
set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME KDEIntegration)
ki18n_install(plasmoid/po)
ki18n_install(kcm/po)
ki18n_install(restore/po)
ki18n_install(dolphin/po)

qt_add_dbus_interface(
    manager_client_sources
    "${PROJECT_SOURCE_DIR}/data/dbus/io.github.btrfsbackup.Manager1.xml"
    Manager1Interface
)
add_library(
    btrfsbackup_kde_manager_client STATIC
    ${manager_client_sources}
    client/BrowseSessionClient.cpp
    client/BrowseSessionClient.hpp
    client/ManagerApi.cpp
    client/ManagerApi.hpp
    client/ManagerResponseParser.cpp
    client/TargetStatusParser.cpp
    client/TargetStatusParser.hpp
)
target_compile_features(btrfsbackup_kde_manager_client PUBLIC cxx_std_23)
target_include_directories(
    btrfsbackup_kde_manager_client
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/client
    PRIVATE
        ${CMAKE_CURRENT_BINARY_DIR}
)
target_link_libraries(
    btrfsbackup_kde_manager_client
    PUBLIC
        btrfsbackup-manager-protocol
        btrfsbackup-status-documents
        Qt6::Core
        Qt6::DBus
)

add_library(
    btrfsbackup_kde_desktop_launcher STATIC
    launcher/DesktopLauncher.cpp
    launcher/DesktopLauncher.hpp
)
target_compile_features(btrfsbackup_kde_desktop_launcher PUBLIC cxx_std_23)
target_include_directories(
    btrfsbackup_kde_desktop_launcher
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/launcher
)
target_link_libraries(
    btrfsbackup_kde_desktop_launcher
    PUBLIC
        Qt6::Core
        KF6::KIOGui
        KF6::Service
)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(btrfsbackup_kde_desktop_launcher PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_library(kio_btrfsbackup MODULE
    kio/BrowseRepositoryClient.cpp
    kio/BrowseRepositoryClient.hpp
    kio/BtrfsBackupWorker.cpp
    kio/BtrfsBackupWorker.hpp
    kio/RepositorySnapshotModel.cpp
    kio/RepositorySnapshotModel.hpp
    kio/SecureBrowsePath.cpp
    kio/SecureBrowsePath.hpp
    kio/btrfsbackup.json
)

set_target_properties(kio_btrfsbackup PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/kf6/kio"
    PREFIX ""
)
install(TARGETS kio_btrfsbackup LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}/qt6/plugins/kf6/kio")
target_compile_features(kio_btrfsbackup PRIVATE cxx_std_23)
target_include_directories(kio_btrfsbackup PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/client ${CMAKE_CURRENT_SOURCE_DIR}/kio)
target_link_libraries(kio_btrfsbackup PRIVATE
    btrfsbackup_kde_manager_client
    btrfsbackup-restore
    btrfsbackup-platform-linux-storage
    KF6::I18n
    KF6::KIOCore
    Qt6::Core
    Qt6::DBus
)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(kio_btrfsbackup PRIVATE -fexceptions -Wall -Wextra -Wpedantic)
endif()

add_library(previousversionsaction MODULE
    dolphin/PreviousVersionsAction.cpp
    dolphin/PreviousVersionsAction.hpp
    dolphin/PreviousVersionsSelection.cpp
    dolphin/PreviousVersionsSelection.hpp
    dolphin/previousversionsaction.json
)
set_target_properties(previousversionsaction PROPERTIES PREFIX "")
target_compile_features(previousversionsaction PRIVATE cxx_std_23)
target_include_directories(previousversionsaction PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/client ${CMAKE_CURRENT_SOURCE_DIR}/dolphin)
target_link_libraries(previousversionsaction PRIVATE
    btrfsbackup_kde_manager_client
    btrfsbackup_kde_desktop_launcher
    KF6::CoreAddons
    KF6::I18n
    KF6::KIOCore
    KF6::KIOWidgets
    KF6::WidgetsAddons
    Qt6::Core
    Qt6::DBus
)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(previousversionsaction PRIVATE -Wall -Wextra -Wpedantic)
endif()
install(TARGETS previousversionsaction LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}/qt6/plugins/kf6/kfileitemaction")

qt_add_executable(btrfs-backup-kde-restore
    restore/main.cpp
    restore/RepositoryCatalogDecoder.cpp
    restore/RepositoryCatalogDecoder.hpp
    restore/RestoreController.cpp
    restore/RestoreController.hpp
    restore/RestoreErrorPresentation.cpp
    restore/RestoreErrorPresentation.hpp
    restore/RestoreJob.cpp
    restore/RestoreJob.hpp
    restore/RestoreSource.cpp
    restore/RestoreSource.hpp
    models/ByteFormatting.cpp
    models/ByteFormatting.hpp
)
qt_add_qml_module(btrfs-backup-kde-restore
    URI org.btrfsbackup.restore
    VERSION 1.0
    NO_IMPORT_SCAN
    QML_FILES
        restore/Main.qml
        restore/RestorePage.qml
)
target_compile_features(btrfs-backup-kde-restore PRIVATE cxx_std_23)
target_include_directories(
    btrfs-backup-kde-restore
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/client
        ${CMAKE_CURRENT_SOURCE_DIR}/models
        ${CMAKE_CURRENT_SOURCE_DIR}/restore
)
target_link_libraries(btrfs-backup-kde-restore PRIVATE
    btrfsbackup_kde_manager_client
    btrfsbackup-platform-linux-base
    btrfsbackup-restore
    btrfsbackup-platform-linux-restore
    btrfsbackup-platform-linux-storage
    KF6::I18n
    KF6::I18nQml
    KF6::JobWidgets
    KF6::KIOGui
    KF6::KIOFileWidgets
    KF6::Notifications
    Qt6::Core
    Qt6::DBus
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::Widgets
)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(btrfs-backup-kde-restore PRIVATE -fexceptions -Wall -Wextra -Wpedantic)
endif()
install(TARGETS btrfs-backup-kde-restore RUNTIME DESTINATION "${KDE_INSTALL_BINDIR}")
install(FILES restore/btrfs-backup-kde-restore.notifyrc DESTINATION "${CMAKE_INSTALL_DATADIR}/knotifications6")
install(FILES restore/io.github.btrfsbackup.Restore.desktop DESTINATION "${KDE_INSTALL_APPDIR}")

add_library(btrfsbackup-runner MODULE
    krunner/BackupRunner.cpp
    krunner/BackupRunner.hpp
    krunner/RunnerCommandParser.cpp
    krunner/RunnerCommandParser.hpp
    krunner/backuprunner.json
)
set_target_properties(btrfsbackup-runner PROPERTIES PREFIX "")
target_compile_features(btrfsbackup-runner PRIVATE cxx_std_23)
target_include_directories(btrfsbackup-runner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/client ${CMAKE_CURRENT_SOURCE_DIR}/krunner)
target_link_libraries(btrfsbackup-runner PRIVATE
    btrfsbackup_kde_manager_client
    btrfsbackup_kde_desktop_launcher
    KF6::I18n
    KF6::Runner
    Qt6::Core
    Qt6::DBus
)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(btrfsbackup-runner PRIVATE -Wall -Wextra -Wpedantic)
endif()
install(TARGETS btrfsbackup-runner LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}/qt6/plugins/kf6/krunner")

add_executable(
    btrfs-backup-kde-monitor
    monitor/CancellationRequestDispatcher.cpp
    monitor/CancellationRequestDispatcher.hpp
    monitor/NotificationDeduplicator.cpp
    monitor/NotificationDeduplicator.hpp
    monitor/BackupProgressJob.cpp
    monitor/BackupProgressJob.hpp
    monitor/BackupProgressMonitor.cpp
    monitor/BackupProgressMonitor.hpp
    monitor/BackupReminderPolicy.cpp
    monitor/BackupReminderPolicy.hpp
    monitor/TerminalNotificationService.cpp
    monitor/TerminalNotificationService.hpp
    monitor/TargetStorageNotificationPolicy.cpp
    monitor/TargetStorageNotificationPolicy.hpp
    settings/BackupReminderSettings.cpp
    settings/BackupReminderSettings.hpp
    monitor/main.cpp
)

if(BUILD_README_SCREENSHOTS)
    qt_add_executable(btrfs-backup-kde-manager-demo EXCLUDE_FROM_ALL
        ../../tools/screenshots/kde-manager-demo.cpp
    )
    target_link_libraries(
        btrfs-backup-kde-manager-demo
        PRIVATE Qt6::Core Qt6::DBus btrfsbackup-manager-protocol
    )
    qt_add_executable(btrfs-backup-kde-screenshot-demo EXCLUDE_FROM_ALL
        monitor/BackupProgressJob.cpp
        monitor/BackupProgressJob.hpp
        ../../tools/screenshots/kde-desktop-demo.cpp
    )
    target_compile_features(btrfs-backup-kde-screenshot-demo PRIVATE cxx_std_23)
    target_include_directories(
        btrfs-backup-kde-screenshot-demo
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/monitor
    )
    target_link_libraries(
        btrfs-backup-kde-screenshot-demo
        PRIVATE
            Qt6::Gui
            KF6::CoreAddons
            KF6::I18n
            KF6::JobWidgets
            KF6::Notifications
    )
endif()
target_compile_features(btrfs-backup-kde-monitor PRIVATE cxx_std_23)
target_compile_definitions(
    btrfs-backup-kde-monitor
    PRIVATE BTRFS_BACKUP_VERSION="${BTRFS_BACKUP_VERSION}"
)
target_link_libraries(
    btrfs-backup-kde-monitor
    PRIVATE
        Qt6::Core
        Qt6::DBus
        Qt6::Gui
        btrfsbackup_kde_manager_client
        btrfsbackup_kde_desktop_launcher
        KF6::CoreAddons
        KF6::ConfigCore
        KF6::I18n
        KF6::JobWidgets
        KF6::Notifications
)
target_include_directories(
    btrfs-backup-kde-monitor
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/settings
)
install(TARGETS btrfs-backup-kde-monitor RUNTIME DESTINATION "${KDE_INSTALL_BINDIR}")
install(
    FILES monitor/io.github.btrfsbackup.ProgressMonitor.desktop
    DESTINATION "${KDE_INSTALL_APPDIR}"
)

add_subdirectory(kcm)
install(
    FILES monitor/btrfs-backup-kde-monitor.notifyrc
    DESTINATION "${CMAKE_INSTALL_DATADIR}/knotifications6"
)
configure_file(
    systemd/btrfs-backup-kde-monitor.service.in
    btrfs-backup-kde-monitor.service
    @ONLY
)
install(
    FILES "${CMAKE_CURRENT_BINARY_DIR}/btrfs-backup-kde-monitor.service"
    DESTINATION lib/systemd/user
)
install(CODE [[
    set(wants_dir "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/systemd/user/graphical-session.target.wants")
    file(MAKE_DIRECTORY "${wants_dir}")
    file(CREATE_LINK
        "../btrfs-backup-kde-monitor.service"
        "${wants_dir}/btrfs-backup-kde-monitor.service"
        SYMBOLIC
    )
]])

set_source_files_properties(
    models/ProfilePresentation.qml
    PROPERTIES
        QT_QML_SINGLETON_TYPE TRUE
        QT_RESOURCE_ALIAS ProfilePresentation.qml
)
set_source_files_properties(models/TargetRepairPanel.qml PROPERTIES QT_RESOURCE_ALIAS TargetRepairPanel.qml)
qt_add_qml_module(btrfsbackup_kde_models
    URI org.btrfsbackup.kde
    VERSION 1.0
    NO_PLUGIN_OPTIONAL
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/org/btrfsbackup/kde
    QML_FILES
        models/ProfilePresentation.qml
        models/TargetRepairPanel.qml
    SOURCES
        models/BackupHistoryModel.cpp
        models/BackupHistoryModel.hpp
        models/BackupStatusModel.cpp
        models/BackupStatusModel.hpp
        models/ProfileDirectoryModel.cpp
        models/ProfileDirectoryModel.hpp
        models/ByteFormatting.cpp
        models/ByteFormatting.hpp
        models/RunStatusModel.cpp
        models/RunStatusModel.hpp
        models/TargetStatusModel.cpp
        models/TargetStatusModel.hpp
)

target_compile_features(btrfsbackup_kde_models PRIVATE cxx_std_23)
target_include_directories(btrfsbackup_kde_models PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/models)
set_target_properties(
    btrfsbackup_kde_models
    PROPERTIES
        CXX_VISIBILITY_PRESET default
        VISIBILITY_INLINES_HIDDEN OFF
)
target_link_libraries(btrfsbackup_kde_models
    PRIVATE
        Qt6::Core
        Qt6::DBus
        Qt6::Qml
        KF6::I18n
        btrfsbackup_kde_desktop_launcher
        btrfsbackup_kde_manager_client
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(btrfsbackup_kde_manager_client PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(btrfs-backup-kde-monitor PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(btrfsbackup_kde_models PRIVATE -Wall -Wextra -Wpedantic)
endif()

set(
    BTRFSBACKUP_KDE_QMLDIR
    "lib/qt6/qml/org/btrfsbackup/kde"
    CACHE PATH
    "Install path for the btrfs-backup KDE QML module"
)
set_target_properties(
    btrfsbackup_kde_modelsplugin
    PROPERTIES PREFIX "lib"
)
set_target_properties(
    btrfsbackup_kde_models
    btrfsbackup_kde_modelsplugin
    PROPERTIES INSTALL_RPATH "$ORIGIN"
)
install(
    TARGETS
        btrfsbackup_kde_models
        btrfsbackup_kde_modelsplugin
    LIBRARY DESTINATION ${BTRFSBACKUP_KDE_QMLDIR}
)
install(
    FILES
        ${CMAKE_BINARY_DIR}/org/btrfsbackup/kde/qmldir
        ${CMAKE_BINARY_DIR}/org/btrfsbackup/kde/btrfsbackup_kde_models.qmltypes
        ${CMAKE_CURRENT_SOURCE_DIR}/models/ProfilePresentation.qml
    DESTINATION ${BTRFSBACKUP_KDE_QMLDIR}
)

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/plasmoid/package/metadata.json.in"
    "${CMAKE_CURRENT_BINARY_DIR}/metadata.json"
    @ONLY
)
set(
    BTRFSBACKUP_PLASMA_PACKAGE_INSTALL_DIR
    "${KDE_INSTALL_DATADIR}/plasma/plasmoids/org.btrfsbackup.plasmoid"
)
install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/plasmoid/package/"
    DESTINATION "${BTRFSBACKUP_PLASMA_PACKAGE_INSTALL_DIR}"
    PATTERN "metadata.json.in" EXCLUDE
)
install(
    FILES "${CMAKE_CURRENT_BINARY_DIR}/metadata.json"
    DESTINATION "${BTRFSBACKUP_PLASMA_PACKAGE_INSTALL_DIR}"
)

add_custom_target(btrfs-backup-kde)
add_dependencies(
    btrfs-backup-kde
    btrfs-backup-kde-monitor
    btrfsbackup_kde_modelsplugin
    kcm_btrfsbackup
    kio_btrfsbackup
    previousversionsaction
    btrfs-backup-kde-restore
    btrfsbackup-runner
    pofiles
    tsfiles
)

if(BUILD_TESTING)
    add_executable(kde-desktop-launcher-tests
        launcher/tests/DesktopLauncherTests.cpp
    )
    target_compile_features(kde-desktop-launcher-tests PRIVATE cxx_std_23)
    target_compile_definitions(
        kde-desktop-launcher-tests
        PRIVATE
            BTRFSBACKUP_RESTORE_DESKTOP_FILE="${CMAKE_CURRENT_SOURCE_DIR}/restore/io.github.btrfsbackup.Restore.desktop"
    )
    target_link_libraries(kde-desktop-launcher-tests PRIVATE btrfsbackup_kde_desktop_launcher)
    add_test(NAME kde-desktop-launcher COMMAND kde-desktop-launcher-tests)
    set_tests_properties(kde-desktop-launcher PROPERTIES LABELS kde)

    add_executable(kde-restore-job-tests
        restore/RestoreErrorPresentation.cpp
        restore/RestoreErrorPresentation.hpp
        restore/RestoreJob.cpp
        restore/RestoreJob.hpp
        restore/tests/RestoreJobTests.cpp
    )
    target_compile_features(kde-restore-job-tests PRIVATE cxx_std_23)
    target_include_directories(kde-restore-job-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/restore)
    target_link_libraries(kde-restore-job-tests PRIVATE
        btrfsbackup-platform-linux-restore
        btrfsbackup-restore
        Qt6::Core
        KF6::CoreAddons
        KF6::I18n
    )
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(kde-restore-job-tests PRIVATE -fexceptions -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME kde-restore-job COMMAND kde-restore-job-tests)
    set_tests_properties(kde-restore-job PROPERTIES LABELS "kde;restore")

    add_executable(kde-restore-presentation-tests
        restore/RepositoryCatalogDecoder.cpp
        restore/RepositoryCatalogDecoder.hpp
        restore/RestoreErrorPresentation.cpp
        restore/RestoreErrorPresentation.hpp
        restore/tests/RestorePresentationTests.cpp
    )
    target_compile_features(kde-restore-presentation-tests PRIVATE cxx_std_23)
    target_include_directories(kde-restore-presentation-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/restore)
    target_link_libraries(kde-restore-presentation-tests PRIVATE
        btrfsbackup-restore
        Qt6::Core
        KF6::I18n
    )
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(kde-restore-presentation-tests PRIVATE -fexceptions -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME kde-restore-presentation COMMAND kde-restore-presentation-tests)
    set_tests_properties(kde-restore-presentation PROPERTIES LABELS "kde;restore")

    add_executable(krunner-command-parser-tests
        krunner/RunnerCommandParser.cpp
        krunner/tests/RunnerCommandParserTests.cpp
    )
    target_compile_features(krunner-command-parser-tests PRIVATE cxx_std_23)
    target_include_directories(krunner-command-parser-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/krunner)
    target_link_libraries(krunner-command-parser-tests PRIVATE Qt6::Core)
    add_test(NAME krunner-command-parser COMMAND krunner-command-parser-tests)
    set_tests_properties(krunner-command-parser PROPERTIES LABELS "kde;krunner")

    add_executable(dolphin-previous-versions-selection-tests
        dolphin/PreviousVersionsSelection.cpp
        dolphin/tests/PreviousVersionsSelectionTests.cpp
    )
    target_compile_features(dolphin-previous-versions-selection-tests PRIVATE cxx_std_23)
    target_include_directories(
        dolphin-previous-versions-selection-tests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/client
            ${CMAKE_CURRENT_SOURCE_DIR}/dolphin
    )
    target_link_libraries(
        dolphin-previous-versions-selection-tests
        PRIVATE
            btrfsbackup_kde_manager_client
            Qt6::Core
    )
    add_test(NAME dolphin-previous-versions-selection COMMAND dolphin-previous-versions-selection-tests)
    set_tests_properties(dolphin-previous-versions-selection PROPERTIES LABELS "kde;dolphin")

    add_executable(dolphin-previous-versions-journey-tests
        dolphin/PreviousVersionsSelection.cpp
        dolphin/tests/PreviousVersionsJourneyTests.cpp
        kio/RepositorySnapshotModel.cpp
        kio/RepositorySnapshotModel.hpp
        restore/RestoreSource.cpp
        restore/RestoreSource.hpp
    )
    target_compile_features(dolphin-previous-versions-journey-tests PRIVATE cxx_std_23)
    target_include_directories(
        dolphin-previous-versions-journey-tests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/client
            ${CMAKE_CURRENT_SOURCE_DIR}/dolphin
            ${CMAKE_CURRENT_SOURCE_DIR}/kio
            ${CMAKE_CURRENT_SOURCE_DIR}/launcher
            ${CMAKE_CURRENT_SOURCE_DIR}/restore
    )
    target_link_libraries(
        dolphin-previous-versions-journey-tests
        PRIVATE
            btrfsbackup_kde_desktop_launcher
            btrfsbackup_kde_manager_client
            Qt6::Core
    )
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(
            dolphin-previous-versions-journey-tests
            PRIVATE -fexceptions -Wall -Wextra -Wpedantic
        )
    endif()
    add_test(NAME dolphin-previous-versions-journey COMMAND dolphin-previous-versions-journey-tests)
    set_tests_properties(dolphin-previous-versions-journey PROPERTIES LABELS "kde;dolphin;kio;restore")

    add_executable(kio-btrfsbackup-metadata-tests kio/tests/PluginMetadataTests.cpp)
    target_compile_features(kio-btrfsbackup-metadata-tests PRIVATE cxx_std_23)
    target_compile_definitions(kio-btrfsbackup-metadata-tests PRIVATE
        BTRFSBACKUP_KIO_PLUGIN="$<TARGET_FILE:kio_btrfsbackup>"
    )
    target_link_libraries(kio-btrfsbackup-metadata-tests PRIVATE Qt6::Core)
    add_dependencies(kio-btrfsbackup-metadata-tests kio_btrfsbackup)
    add_test(NAME kio-btrfsbackup-metadata COMMAND kio-btrfsbackup-metadata-tests)
    set_tests_properties(kio-btrfsbackup-metadata PROPERTIES LABELS "kde;kio")

    add_executable(kio-repository-snapshot-model-tests
        kio/RepositorySnapshotModel.cpp
        kio/RepositorySnapshotModel.hpp
        kio/tests/RepositorySnapshotModelTests.cpp
    )
    target_compile_features(kio-repository-snapshot-model-tests PRIVATE cxx_std_23)
    target_include_directories(kio-repository-snapshot-model-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/kio)
    target_link_libraries(kio-repository-snapshot-model-tests PRIVATE btrfsbackup-manager-protocol Qt6::Core)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(kio-repository-snapshot-model-tests PRIVATE -fexceptions -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME kio-repository-snapshot-model COMMAND kio-repository-snapshot-model-tests)
    set_tests_properties(kio-repository-snapshot-model PROPERTIES LABELS "kde;kio")

    add_executable(kio-secure-browse-path-tests
        kio/SecureBrowsePath.cpp
        kio/SecureBrowsePath.hpp
        kio/tests/SecureBrowsePathTests.cpp
    )
    target_compile_features(kio-secure-browse-path-tests PRIVATE cxx_std_23)
    target_include_directories(kio-secure-browse-path-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/kio)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(kio-secure-browse-path-tests PRIVATE -fexceptions -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME kio-secure-browse-path COMMAND kio-secure-browse-path-tests)
    set_tests_properties(kio-secure-browse-path PROPERTIES LABELS "kde;kio")

    add_executable(
        kio-snapshot-interop-probe
        spikes/KioSnapshotInteropProbe.cpp
    )
    target_compile_features(kio-snapshot-interop-probe PRIVATE cxx_std_23)
    target_link_libraries(kio-snapshot-interop-probe PRIVATE Qt6::Core)
    add_test(NAME kio-snapshot-interop-probe COMMAND kio-snapshot-interop-probe)
    set_tests_properties(kio-snapshot-interop-probe PROPERTIES LABELS kde)

    add_executable(
        kde-manager-api-tests
        client/tests/ManagerApiTests.cpp
    )
    target_compile_features(kde-manager-api-tests PRIVATE cxx_std_23)
    target_link_libraries(kde-manager-api-tests PRIVATE btrfsbackup_kde_manager_client Qt6::Core)
    add_test(NAME kde-manager-api COMMAND kde-manager-api-tests)
    set_tests_properties(kde-manager-api PROPERTIES LABELS kde)

    add_executable(
        kde-target-status-model-tests
        models/ByteFormatting.cpp
        models/ByteFormatting.hpp
        models/TargetStatusModel.cpp
        models/TargetStatusModel.hpp
        models/tests/TargetStatusModelTests.cpp
    )
    target_compile_features(kde-target-status-model-tests PRIVATE cxx_std_23)
    target_include_directories(
        kde-target-status-model-tests
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/models
    )
    target_link_libraries(
        kde-target-status-model-tests
        PRIVATE
            Qt6::Core
            btrfsbackup_kde_manager_client
    )
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(kde-target-status-model-tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME kde-target-status-model COMMAND kde-target-status-model-tests)
    set_tests_properties(kde-target-status-model PROPERTIES LABELS kde)

    add_executable(
        kde-status-models-tests
        models/BackupHistoryModel.cpp
        models/BackupHistoryModel.hpp
        models/ByteFormatting.cpp
        models/ByteFormatting.hpp
        models/RunStatusModel.cpp
        models/RunStatusModel.hpp
        models/tests/StatusModelsTests.cpp
    )
    target_compile_features(kde-status-models-tests PRIVATE cxx_std_23)
    target_include_directories(
        kde-status-models-tests
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/models
    )
    target_link_libraries(
        kde-status-models-tests
        PRIVATE
            Qt6::Core
            btrfsbackup_kde_manager_client
    )
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(kde-status-models-tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME kde-status-models COMMAND kde-status-models-tests)
    set_tests_properties(kde-status-models PROPERTIES LABELS kde)

    add_executable(
        plasma-progress-job-tests
        monitor/BackupProgressJob.cpp
        monitor/BackupProgressJob.hpp
        monitor/tests/BackupProgressJobTests.cpp
    )
    target_compile_features(plasma-progress-job-tests PRIVATE cxx_std_23)
    target_include_directories(
        plasma-progress-job-tests
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/monitor
    )
    target_link_libraries(
        plasma-progress-job-tests
        PRIVATE
            Qt6::Core
            btrfsbackup_kde_manager_client
            KF6::CoreAddons
            KF6::I18n
    )
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(plasma-progress-job-tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME plasma-progress-job COMMAND plasma-progress-job-tests)
    set_tests_properties(plasma-progress-job PROPERTIES LABELS kde)

    add_executable(
        kde-terminal-notification-tests
        monitor/BackupReminderPolicy.cpp
        monitor/BackupReminderPolicy.hpp
        monitor/TargetStorageNotificationPolicy.cpp
        monitor/TargetStorageNotificationPolicy.hpp
        monitor/NotificationDeduplicator.cpp
        monitor/NotificationDeduplicator.hpp
        monitor/TerminalNotificationService.cpp
        monitor/TerminalNotificationService.hpp
        monitor/tests/TerminalNotificationServiceTests.cpp
    )
    target_compile_features(kde-terminal-notification-tests PRIVATE cxx_std_23)
    target_include_directories(
        kde-terminal-notification-tests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/monitor
            ${CMAKE_CURRENT_SOURCE_DIR}/settings
            ${CMAKE_CURRENT_SOURCE_DIR}/client
    )
    target_link_libraries(
        kde-terminal-notification-tests
        PRIVATE
            Qt6::Core
            KF6::CoreAddons
            KF6::I18n
            KF6::Notifications
            btrfsbackup_kde_desktop_launcher
            btrfsbackup_kde_manager_client
    )
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(kde-terminal-notification-tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME kde-terminal-notification COMMAND kde-terminal-notification-tests)
    set_tests_properties(kde-terminal-notification PROPERTIES LABELS kde)

    add_custom_target(btrfs-backup-kde-tests)
    add_dependencies(
        btrfs-backup-kde-tests
        dolphin-previous-versions-selection-tests
        dolphin-previous-versions-journey-tests
        kde-desktop-launcher-tests
        kde-manager-api-tests
        kde-restore-job-tests
        kde-restore-presentation-tests
        kde-terminal-notification-tests
        kio-btrfsbackup-metadata-tests
        kio-repository-snapshot-model-tests
        kio-secure-browse-path-tests
        kio-snapshot-interop-probe
        plasma-progress-job-tests
        kde-status-models-tests
        kde-target-status-model-tests
        krunner-command-parser-tests
    )

    find_program(
        QML_EXECUTABLE
        NAMES qml
        PATHS /usr/lib/qt6/bin
        NO_DEFAULT_PATH
    )
    find_program(QML_EXECUTABLE NAMES qml)
    find_program(
        QML_TEST_RUNNER_EXECUTABLE
        NAMES qmltestrunner
        PATHS /usr/lib/qt6/bin
        NO_DEFAULT_PATH
    )
    find_program(QML_TEST_RUNNER_EXECUTABLE NAMES qmltestrunner)
    if(QML_EXECUTABLE)
        add_test(
            NAME plasma-backend-qml-smoke
            COMMAND
                ${CMAKE_COMMAND} -E env
                QT_QPA_PLATFORM=offscreen
                ${QML_EXECUTABLE}
                -I ${CMAKE_BINARY_DIR}
                ${CMAKE_CURRENT_SOURCE_DIR}/plasmoid/tests/backend-smoke.qml
        )
        add_test(
            NAME plasma-transfer-rate
            COMMAND
                ${CMAKE_COMMAND} -E env
                QT_QPA_PLATFORM=offscreen
                ${QML_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/plasmoid/tests/transfer-rate.qml
        )
        add_test(
            NAME plasma-config-qml-smoke
            COMMAND
                ${CMAKE_COMMAND} -E env
                QT_QPA_PLATFORM=offscreen
                ${QML_EXECUTABLE}
                -I ${CMAKE_BINARY_DIR}
                ${CMAKE_CURRENT_SOURCE_DIR}/plasmoid/tests/config-smoke.qml
        )
        add_test(
            NAME kde-kcm-qml-smoke
            COMMAND
                ${CMAKE_COMMAND} -E env
                QT_QPA_PLATFORM=offscreen
                ${QML_EXECUTABLE}
                -I ${CMAKE_BINARY_DIR}
                ${CMAKE_CURRENT_SOURCE_DIR}/kcm/tests/kcm-smoke.qml
        )
        add_test(
            NAME kde-kcm-new-profile-adoption
            COMMAND
                ${CMAKE_COMMAND} -E env
                QT_QPA_PLATFORM=offscreen
                ${QML_EXECUTABLE}
                -I ${CMAKE_BINARY_DIR}
                ${CMAKE_CURRENT_SOURCE_DIR}/kcm/tests/new-profile-adoption.qml
        )
        add_test(
            NAME kde-kcm-new-profile-free-space
            COMMAND
                ${CMAKE_COMMAND} -E env
                QT_QPA_PLATFORM=offscreen
                ${QML_EXECUTABLE}
                -I ${CMAKE_BINARY_DIR}
                ${CMAKE_CURRENT_SOURCE_DIR}/kcm/tests/new-profile-free-space.qml
        )
        add_test(
            NAME kde-kcm-notification-settings
            COMMAND
                ${CMAKE_COMMAND} -E env
                QT_QPA_PLATFORM=offscreen
                ${QML_EXECUTABLE}
                -I ${CMAKE_BINARY_DIR}
                ${CMAKE_CURRENT_SOURCE_DIR}/kcm/tests/notification-settings.qml
        )
        add_test(
            NAME plasma-target-storage-usage
            COMMAND
                ${CMAKE_COMMAND} -E env
                QT_QPA_PLATFORM=offscreen
                QT_QUICK_CONTROLS_STYLE=Basic
                ${QML_EXECUTABLE}
                -I ${CMAKE_BINARY_DIR}
                ${CMAKE_CURRENT_SOURCE_DIR}/plasmoid/tests/target-storage-usage.qml
        )
        set_tests_properties(
            plasma-backend-qml-smoke
            kde-kcm-qml-smoke
            kde-kcm-new-profile-adoption
            kde-kcm-new-profile-free-space
            kde-kcm-notification-settings
            plasma-config-qml-smoke
            plasma-target-storage-usage
            plasma-transfer-rate
            PROPERTIES
                LABELS kde
                TIMEOUT 10
        )
    endif()
    if(QML_TEST_RUNNER_EXECUTABLE)
        add_test(
            NAME kde-restore-success
            COMMAND
                ${CMAKE_COMMAND} -E env
                QT_QPA_PLATFORM=offscreen
                QT_QUICK_CONTROLS_STYLE=Basic
                ${QML_TEST_RUNNER_EXECUTABLE}
                -input ${CMAKE_CURRENT_SOURCE_DIR}/restore/tests/restore-success.qml
                -import ${CMAKE_BINARY_DIR}
                -o -,txt
        )
        add_test(
            NAME kde-kcm-profile-unlocking-layout
            COMMAND
                ${CMAKE_COMMAND} -E env
                QT_QPA_PLATFORM=offscreen
                ${QML_TEST_RUNNER_EXECUTABLE}
                -input ${CMAKE_CURRENT_SOURCE_DIR}/kcm/tests/profile-unlocking-layout.qml
                -import ${CMAKE_BINARY_DIR}
                -o -,txt
        )
        add_test(
            NAME kde-kcm-profile-device-connection
            COMMAND
                ${CMAKE_COMMAND} -E env
                QT_QPA_PLATFORM=offscreen
                ${QML_TEST_RUNNER_EXECUTABLE}
                -input ${CMAKE_CURRENT_SOURCE_DIR}/kcm/tests/profile-device-connection.qml
                -import ${CMAKE_BINARY_DIR}
                -o -,txt
        )
        add_test(
            NAME kde-kcm-profile-sources-actions
            COMMAND
                ${CMAKE_COMMAND} -E env
                QT_QPA_PLATFORM=offscreen
                ${QML_TEST_RUNNER_EXECUTABLE}
                -input ${CMAKE_CURRENT_SOURCE_DIR}/kcm/tests/profile-sources-actions.qml
                -import ${CMAKE_BINARY_DIR}
                -o -,txt
        )
        add_test(
            NAME kde-kcm-unsupported-profile-retirement
            COMMAND
                ${CMAKE_COMMAND} -E env
                QT_QPA_PLATFORM=offscreen
                ${QML_TEST_RUNNER_EXECUTABLE}
                -input ${CMAKE_CURRENT_SOURCE_DIR}/kcm/tests/unsupported-profile-retirement.qml
                -import ${CMAKE_BINARY_DIR}
                -o -,txt
        )
        add_test(
            NAME kde-profile-presentation
            COMMAND
                ${CMAKE_COMMAND} -E env
                QT_QPA_PLATFORM=offscreen
                ${QML_TEST_RUNNER_EXECUTABLE}
                -input ${CMAKE_CURRENT_SOURCE_DIR}/models/tests/profile-presentation.qml
                -import ${CMAKE_BINARY_DIR}
                -o -,txt
        )
        add_test(
            NAME kde-target-repair
            COMMAND
                ${CMAKE_COMMAND} -E env
                QT_QPA_PLATFORM=offscreen
                ${QML_TEST_RUNNER_EXECUTABLE}
                -input ${CMAKE_CURRENT_SOURCE_DIR}/models/tests/target-repair.qml
                -import ${CMAKE_BINARY_DIR}
                -o -,txt
        )
        set_tests_properties(
            kde-restore-success
            kde-kcm-profile-unlocking-layout
            kde-kcm-profile-device-connection
            kde-kcm-profile-sources-actions
            kde-kcm-unsupported-profile-retirement
            kde-profile-presentation
            kde-target-repair
            PROPERTIES
                LABELS kde
                TIMEOUT 10
        )
    endif()
endif()
