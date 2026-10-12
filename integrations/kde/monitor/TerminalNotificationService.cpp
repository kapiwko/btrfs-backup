// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "TerminalNotificationService.hpp"

#include "BackupReminderPolicy.hpp"
#include "DesktopLauncher.hpp"
#include "TargetStorageNotificationPolicy.hpp"

#include <KLocalizedString>
#include <KFormat>
#include <KNotification>

#include <utility>

namespace btrfsbackup::kde::monitor {

namespace {

constexpr auto notification_component = "btrfs-backup-kde-monitor";

QString display_name(const QString& profile_id, const QString& profile_name) {
    return profile_name.isEmpty() ? profile_id : profile_name;
}

QString friendly_error(const QString& error_code) {
    if (error_code == QStringLiteral("target.btrfs_uuid_mismatch"))
        return i18n("The connected device is not the configured backup target.");
    if (error_code == QStringLiteral("repository.recovery_required"))
        return i18n("The backup repository needs recovery before it can be used.");
    if (error_code.startsWith(QStringLiteral("transfer.")))
        return i18n("Backup data could not be transferred.");
    if (error_code.startsWith(QStringLiteral("hook.")))
        return i18n("A configured backup hook failed.");
    return i18n("The operation could not be completed.");
}

} // namespace

TerminalNotificationService::TerminalNotificationService(QString state_path, Publisher publisher)
    : deduplicator_(std::move(state_path)),
      publisher_(publisher ? std::move(publisher) : &TerminalNotificationService::publish_to_desktop) {
}

void TerminalNotificationService::publish(
    const QString& profile_id,
    const QString& run_id,
    const QString& profile_name,
    const QString& operation_kind,
    const QString& terminal_state,
    const QString& error_code
) {
    if (profile_id.isEmpty() || run_id.isEmpty()) {
        return;
    }

    TerminalNotificationMessage message;
    message.profile_id = profile_id;
    const QString name = display_name(profile_id, profile_name);
    const bool target_validation = operation_kind == QStringLiteral("target-validation");
    if (terminal_state == QStringLiteral("succeeded")) {
        message.event_id = QStringLiteral("backupSucceeded");
        message.title = i18n("Backup completed");
        message.text = i18n("Backup “%1” completed successfully.", name);
    } else if (terminal_state == QStringLiteral("validated")) {
        message.event_id = QStringLiteral("targetValidated");
        message.title = i18n("Backup target checked");
        message.text = i18n("The backup target for “%1” passed validation.", name);
    } else if (terminal_state == QStringLiteral("skipped")) {
        message.event_id = QStringLiteral("backupSkipped");
        message.title = i18n("Backup skipped");
        message.text = i18n("Backup “%1” was already completed for this period.", name);
    } else if (terminal_state == QStringLiteral("failed")) {
        message.event_id = target_validation
            ? QStringLiteral("targetValidationFailed")
            : QStringLiteral("backupFailed");
        message.title = target_validation ? i18n("Backup target check failed") : i18n("Backup failed");
        message.text = friendly_error(error_code);
        message.error_code = error_code;
    } else if (terminal_state == QStringLiteral("cancelled")) {
        message.event_id = target_validation
            ? QStringLiteral("targetValidationCancelled")
            : QStringLiteral("backupCancelled");
        message.title = target_validation ? i18n("Backup target check cancelled") : i18n("Backup cancelled");
        message.text = target_validation
            ? i18n("The backup target check for “%1” was cancelled.", name)
            : i18n("Backup “%1” was cancelled.", name);
    } else {
        return;
    }

    if (!deduplicator_.claim(profile_id, run_id, message.event_id)) {
        return;
    }
    publisher_(message);
}

void TerminalNotificationService::publish_backup_reminder(
    const QString& profile_id,
    const QString& profile_name,
    const QString& target_name,
    const BackupReminder& reminder
) {
    if (profile_id.isEmpty() || reminder.level == BackupReminderLevel::none ||
        reminder.baseline_key.isEmpty()) {
        return;
    }

    TerminalNotificationMessage message;
    message.profile_id = profile_id;
    const QString name = display_name(profile_id, profile_name);
    if (reminder.level == BackupReminderLevel::critical) {
        message.event_id = QStringLiteral("backupOverdueCritical");
        message.title = i18n("Backup critically overdue");
    } else {
        message.event_id = QStringLiteral("backupOverdueWarning");
        message.title = i18n("Backup overdue");
    }
    message.text = reminder.has_success
        ? i18np(
              "The last successful backup of “%2” was %1 day ago.",
              "The last successful backup of “%2” was %1 days ago.",
              reminder.overdue_days,
              name
          )
        : i18np(
              "No successful backup of “%2” has been recorded for at least %1 day.",
              "No successful backup of “%2” has been recorded for at least %1 days.",
              reminder.overdue_days,
              name
          );
    message.text += target_name.isEmpty()
        ? QStringLiteral(" ") + i18n("Connect the backup disk to create one.")
        : QStringLiteral(" ") + i18n("Connect “%1” to create one.", target_name);

    if (!deduplicator_.claim(profile_id, reminder.baseline_key, message.event_id))
        return;
    publisher_(message);
}

void TerminalNotificationService::publish_target_storage(
    const QString& profile_id,
    const QString& profile_name,
    const QString& target_name,
    const TargetStorageNotification& storage
) {
    constexpr auto warning_event = "targetSpaceLow";
    constexpr auto critical_event = "targetSpaceCritical";
    if (profile_id.isEmpty())
        return;
    if (storage.level == TargetStorageNotificationLevel::none) {
        deduplicator_.clear(profile_id, QLatin1String(warning_event));
        deduplicator_.clear(profile_id, QLatin1String(critical_event));
        return;
    }

    TerminalNotificationMessage message;
    message.profile_id = profile_id;
    if (storage.level == TargetStorageNotificationLevel::critical) {
        message.event_id = QLatin1String(critical_event);
        message.title = i18n("Backup target space is critical");
        static_cast<void>(deduplicator_.claim(
            profile_id,
            QStringLiteral("current-low-space-state"),
            QLatin1String(warning_event)
        ));
    } else {
        message.event_id = QLatin1String(warning_event);
        message.title = i18n("Backup target space is running low");
    }
    const QString target = target_name.isEmpty() ? i18n("backup target") : target_name;
    message.text = i18n(
        "%1% (%2) is available on “%3” for backup “%4”. Free some space or adjust retention.",
        storage.available_percent,
        KFormat{}.formatByteSize(static_cast<double>(storage.available_bytes)),
        target,
        display_name(profile_id, profile_name)
    );
    if (!deduplicator_.claim(
            profile_id,
            QStringLiteral("current-low-space-state"),
            message.event_id
        )) {
        return;
    }
    publisher_(message);
}

void TerminalNotificationService::publish_target_repair(const QString& profile_id, const QString& profile_name, bool read_only, const QString& state, const QString& operation_id) {
    const auto event = QStringLiteral("targetRepairRequired");
    if (profile_id.isEmpty() || state == QStringLiteral("running"))
        return;
    const bool attention = read_only || state == QStringLiteral("repair-required") || state == QStringLiteral("unsupported") ||
        state == QStringLiteral("failed") || state == QStringLiteral("interrupted");
    if (!attention) {
        if (state == QStringLiteral("healthy") || state == QStringLiteral("repaired"))
            deduplicator_.clear(profile_id, event);
        return;
    }
    if (!deduplicator_.claim(profile_id, operation_id.isEmpty() ? QStringLiteral("readonly-target") : operation_id + state, event))
        return;
    publisher_({.event_id = event, .title = i18n("Backup disk needs attention"), .text = state == QStringLiteral("repair-required") ? i18n("The disk for “%1” requires metadata repair. Open the profile to review diagnostics and start repair.", display_name(profile_id, profile_name)) : i18n("Check the disk for “%1” before the next backup. Open the profile for disk diagnostics.", display_name(profile_id, profile_name)), .error_code = state == QStringLiteral("repair-required") ? QStringLiteral("target.repair-required") : QStringLiteral("target.diagnosis-required"), .profile_id = profile_id});
}

void TerminalNotificationService::publish_to_desktop(const TerminalNotificationMessage& message) {
    auto* notification = new KNotification(message.event_id, KNotification::CloseOnTimeout);
    notification->setComponentName(QLatin1String(notification_component));
    notification->setTitle(message.title);
    QString text = message.text.toHtmlEscaped();
    if (!message.error_code.isEmpty()) {
        text += QStringLiteral("<br/><small>%1</small>").arg(i18n("Code: %1", message.error_code).toHtmlEscaped());
    }
    notification->setText(text);
    notification->setIconName(QStringLiteral("drive-harddisk"));

    auto* details = notification->addAction(i18n("Show details"));
    QObject::connect(details, &KNotificationAction::activated, [profile_id = message.profile_id]() {
        launcher::launch(launcher::open_backup_settings(profile_id));
    });
    auto* settings = notification->addAction(i18n("Configure notifications"));
    QObject::connect(settings, &KNotificationAction::activated, []() {
        launcher::launch(launcher::open_notification_settings());
    });
    notification->sendEvent();
}

} // namespace btrfsbackup::kde::monitor
