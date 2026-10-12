// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtTest
import org.btrfsbackup.kde as BtrfsBackup

Item {
    width: 700
    height: 700
    QtObject {
        id: status
        property bool repairSupported: true
        property bool managerConnected: true
        property bool operationPending: false
        property bool profileEnabled: true
        property bool configurationValid: true
        property bool browseSupported: true
        property var run: ({state: "idle"})
        property var target: ({connected: true, repair: {}, repairRunning: false, repairRecommended: false, readOnly: false})
        property var requests: []
        function repairTarget(apply) { requests = requests.concat([apply]); }
    }
    BtrfsBackup.TargetRepairPanel {
        id: panel
        width: 660
        profileStatus: status
    }
    TestCase {
        name: "TargetRepair"
        when: windowShown
        function init() {
            status.requests = [];
            status.run = {state: "idle"};
            status.target = {connected: true, repair: {}, repairRunning: false, repairRecommended: false, readOnly: false};
        }
        function report(state, stage = "complete") {
            status.target = {connected: true, repair: {state: state, stage: stage, operationId: "repair-123", checkExitCode: 1},
                repairRunning: state === "running", repairRecommended: state === "repair-required" || state === "interrupted", readOnly: false};
        }
        function test_readOnlyRecommendsDiagnosisWithoutOfferingBlindRepair() {
            status.target = {connected: true, repair: {}, repairRunning: false, repairRecommended: true, readOnly: true};
            verify(findChild(panel, "repairRequiredWarning").visible);
            verify(findChild(panel, "diagnoseDiskButton").enabled);
            verify(!findChild(panel, "repairDiskButton").visible);
            verify(!BtrfsBackup.ProfilePresentation.canStart(status));
        }
        function test_repairRequiresConfirmationAndExplicitApply() {
            report("repair-required");
            const button = findChild(panel, "repairDiskButton");
            verify(button.visible && button.enabled);
            button.clicked();
            const dialog = findChild(panel, "repairConfirmation");
            tryCompare(dialog, "visible", true);
            compare(status.requests.length, 0);
            dialog.reject();
            compare(status.requests.length, 0);
            button.clicked();
            dialog.accept();
            compare(status.requests, [true]);
        }
        function test_diagnosisNeverAppliesRepair() {
            findChild(panel, "diagnoseDiskButton").clicked();
            findChild(panel, "repairConfirmation").accept();
            compare(status.requests, [false]);
        }
        function test_activeRepairBlocksConflictingActions() {
            report("running", "repairing");
            verify(findChild(panel, "repairProgress").visible);
            verify(!findChild(panel, "diagnoseDiskButton").enabled);
            verify(!BtrfsBackup.ProfilePresentation.canStart(status));
            verify(!BtrfsBackup.ProfilePresentation.canBrowse(status));
            verify(!BtrfsBackup.ProfilePresentation.canEject(status));
            findChild(panel, "repairDetailsButton").checked = true;
            const diagnostics = findChild(panel, "repairDiagnostics");
            verify(diagnostics.visible && diagnostics.text.includes("repair-123") && diagnostics.text.includes("repairing"));
        }
        function test_interruptedRepairRequiresNewDiagnosis() {
            report("interrupted", "repairing");
            verify(findChild(panel, "repairRequiredWarning").visible);
            verify(findChild(panel, "diagnoseDiskButton").enabled);
            verify(!findChild(panel, "repairDiskButton").visible);
        }
    }
}
