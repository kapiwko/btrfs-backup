// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import "../ui" as KcmUi

Item {
    width: 800
    height: 600

    QtObject {
        id: target
        property bool connected: true
        property string name: "backupdisk"
        property string state: "unlocked"
        property bool storageKnown: false
        property real usagePercent: 0
        property string usedText: ""
        property string availableText: ""
    }

    QtObject {
        id: run
        property string state: "success"
        property string targetName: ""
        property string lastSuccessAt: ""
        property string errorCode: ""
    }

    QtObject {
        id: status
        property var target: target
        property var run: run
        property bool profileEnabled: false
        property string lastError: ""
    }

    KcmUi.ProfileDetails {
        id: details
        width: parent.width
        profileStatus: status
        targetNameHint: ""
    }

    TestCase {
        name: "ProfileDeviceConnection"
        when: windowShown

        function test_connectionIsIndependentOfTargetState() {
            const connection = findChild(details, "deviceConnectionState")
            verify(connection !== null)
            compare(connection.text, "Connected")
            compare(target.state, "unlocked")

            target.connected = false
            wait(0)
            compare(connection.text, "Disconnected")
            compare(target.state, "unlocked")
        }

        function test_runResult_data() {
            return [
                {tag: "cancelled", state: "cancelled", code: "backup.cancelled", lastError: "",
                    text: "Backup cancelled", severity: Kirigami.MessageType.Information, shown: true},
                {tag: "failed", state: "failed", code: "backup.failed", lastError: "",
                    text: "Backup failed", severity: Kirigami.MessageType.Error, shown: true},
                {tag: "specific-error", state: "failed", code: "transfer.failed", lastError: "",
                    text: "Backup failed with code transfer.failed", severity: Kirigami.MessageType.Error, shown: true},
                {tag: "operation-error-after-cancellation", state: "cancelled", code: "backup.cancelled",
                    lastError: "Could not start backup", text: "Could not start backup",
                    severity: Kirigami.MessageType.Error, shown: true},
                {tag: "succeeded", state: "succeeded", code: "", lastError: "", shown: false}
            ]
        }

        function test_runResult(data) {
            run.state = data.state
            run.errorCode = data.code
            status.lastError = data.lastError

            const message = findChild(details, "runResultMessage")
            verify(message !== null)
            compare(message.visible, data.shown)
            if (data.shown) {
                compare(message.text, data.text)
                compare(message.type, data.severity)
            }
        }
    }
}
