// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.ki18n as KI18n
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: root
    required property var profileStatus
    readonly property var target: profileStatus?.target ?? null
    readonly property var report: target?.repair ?? ({})
    readonly property string repairState: report.state ?? "unknown"
    readonly property bool running: target?.repairRunning ?? false
    readonly property bool recommended: target?.repairRecommended ?? false
    readonly property bool canCheck: (profileStatus?.repairSupported ?? false)
        && (profileStatus?.configurationValid ?? true)
        && (profileStatus?.managerConnected ?? false) && (target?.connected ?? false)
        && !(profileStatus?.operationPending ?? false) && !running
        && ["starting", "running", "validating"].indexOf(profileStatus?.run?.state ?? "") < 0
    property bool applyRepair: false
    visible: (profileStatus?.repairSupported ?? false) || recommended
    spacing: Kirigami.Units.smallSpacing

    KI18n.KI18nContext {
        id: translations
        translationDomain: "plasma_applet_org.btrfsbackup.plasmoid"
    }

    Kirigami.Heading {
        Layout.fillWidth: true
        level: 3
        text: translations.i18n("Disk health and repair")
    }

    Kirigami.InlineMessage {
        objectName: "repairRequiredWarning"
        Layout.fillWidth: true
        visible: root.recommended && !root.running
        type: root.repairState === "repair-required" ? Kirigami.MessageType.Error : Kirigami.MessageType.Warning
        text: root.resultText()
    }

    QQC2.Label {
        Layout.fillWidth: true
        visible: !root.recommended || root.running
        text: root.running ? root.stageText() : root.resultText()
        wrapMode: Text.Wrap
    }

    QQC2.ProgressBar {
        objectName: "repairProgress"
        Layout.fillWidth: true
        visible: root.running
        indeterminate: true
        Accessible.name: root.stageText()
    }

    Flow {
        Layout.fillWidth: true
        spacing: Kirigami.Units.smallSpacing
        QQC2.Button {
            objectName: "diagnoseDiskButton"
            text: translations.i18n("Check disk")
            icon.name: "tools-check-spelling"
            enabled: root.canCheck
            onClicked: { root.applyRepair = false; confirmation.open(); }
        }
        QQC2.Button {
            objectName: "repairDiskButton"
            text: translations.i18n("Repair disk")
            icon.name: "tools-wizard"
            visible: root.repairState === "repair-required"
            enabled: root.canCheck
            onClicked: { root.applyRepair = true; confirmation.open(); }
        }
        QQC2.Button {
            objectName: "repairDetailsButton"
            text: translations.i18n("Diagnostic details")
            checkable: true
            id: showDetails
        }
    }

    QQC2.TextArea {
        objectName: "repairDiagnostics"
        id: diagnostics
        Layout.fillWidth: true
        visible: showDetails.checked
        readOnly: true
        selectByMouse: true
        wrapMode: TextEdit.Wrap
        textFormat: TextEdit.PlainText
        text: translations.i18n("State: %1\nStage: %2\nOperation: %3\nUpdated: %4\nCheck exit code: %5\nMetadata verified: %6\nSnapshot records preserved: %7\nFile contents were not checksum-verified.",
            root.repairState, root.report.stage ?? "idle", root.report.operationId || "—", root.report.updatedAt || "—",
            (root.report.checkExitCode ?? -1) < 0 ? "—" : String(root.report.checkExitCode),
            root.report.metadataVerified ? translations.i18n("Yes") : translations.i18n("Not confirmed"),
            root.report.rootsPreserved ? translations.i18n("Yes") : translations.i18n("Not confirmed"))
    }

    QQC2.Button {
        visible: showDetails.checked
        text: translations.i18n("Copy diagnostics")
        icon.name: "edit-copy"
        onClicked: { diagnostics.selectAll(); diagnostics.copy(); diagnostics.deselect(); }
    }

    QQC2.Dialog {
        id: confirmation
        objectName: "repairConfirmation"
        title: root.applyRepair ? translations.i18n("Repair disk") : translations.i18n("Check disk")
        modal: true
        parent: QQC2.Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(520, (parent?.width ?? 560) - Kirigami.Units.largeSpacing * 2)
        standardButtons: QQC2.Dialog.Ok | QQC2.Dialog.Cancel
        contentItem: QQC2.Label {
            wrapMode: Text.Wrap
            text: root.applyRepair
                ? translations.i18n("The disk will be taken offline. Metadata will be saved and repair tested on a local image before the disk is modified. Existing backups are preserved. Keep the disk connected and this computer powered on until verification finishes. Administrator authentication is required.")
                : translations.i18n("Close files opened from backups. The disk will be taken offline for a metadata check, which can take a long time. This check does not repair the filesystem. Administrator authentication is required.")
        }
        onAccepted: if (root.canCheck) root.profileStatus.repairTarget(root.applyRepair)
    }

    function resultText() {
        if (root.target?.readOnly)
            return translations.i18n("The backup disk is read-only. Check its metadata before starting another backup.");
        switch (root.repairState) {
        case "repair-required": return translations.i18n("The disk requires metadata repair. The detected problem is supported by the repair tool.");
        case "unsupported": return translations.i18n("The check reported unsupported damage or could not finish. No repair was performed. Review diagnostic details before proceeding.");
        case "failed": return translations.i18n("Disk maintenance failed. The last stage is shown in diagnostic details. Keep the recovery evidence and check the disk again before using it.");
        case "interrupted": return translations.i18n("Disk maintenance was interrupted. Check the disk again before using it; the previous operation was not verified.");
        case "healthy": return translations.i18n("The metadata check passed. The disk remains unmounted; open backups to mount it again.");
        case "repaired": return translations.i18n("Repair and verification passed. Snapshot records are unchanged. Open backups to mount the disk again.");
        default: return translations.i18n("Check the disk if backups fail or the filesystem becomes read-only.");
        }
    }

    function stageText() {
        switch (root.report.stage) {
        case "preparing": return translations.i18n("Unlocking and taking the disk offline…");
        case "checking": return translations.i18n("Checking filesystem metadata…");
        case "saving-metadata": return translations.i18n("Saving metadata and preparing the trial image…");
        case "trial-repair": return translations.i18n("Testing repair on the image…");
        case "trial-verification": return translations.i18n("Verifying the trial repair and snapshot records…");
        case "repairing": return translations.i18n("Repairing the disk. Keep it connected…");
        case "verifying": return translations.i18n("Verifying the repaired disk and snapshot records…");
        default: return translations.i18n("Disk maintenance is running…");
        }
    }
}
