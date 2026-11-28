// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include <backup/execution/BackupActionExecutor.hpp>

#include <type_traits>
#include <format>

namespace btrfsbackup::backup::execution {

namespace {

class BackupTransferEventAdapter final : public btrfsbackup::backup::transfer::ITransferEventSink {
  public:
    explicit BackupTransferEventAdapter(BackupActionExecutionContext& context)
        : context_(context) {
    }

    void on_transfer_event(const btrfsbackup::backup::transfer::TransferEvent& event) override {
        if (event.kind != btrfsbackup::backup::transfer::TransferEventKind::Progress) {
            return;
        }
        context_.events.on_backup_run_event(TransferProgress{
            .profile_id = context_.plan.profile_id,
            .run_id = context_.plan.run_id,
            .source_id = context_.source.source_id,
            .source_index = context_.source_index,
            .stage = event.activity == btrfsbackup::backup::transfer::TransferActivity::Sizing ? BackupTransferStage::Sizing : BackupTransferStage::Transferring,
            .bytes_transferred = event.bytes_transferred,
            .bytes_produced = event.bytes_produced,
            .bytes_total_estimated = event.bytes_total_estimated,
            .run_bytes_transferred = context_.completed_run_bytes + event.bytes_transferred,
            .delta_bytes = event.delta_bytes,
            .elapsed_ms = event.elapsed_ms,
            .speed_bps = event.speed_bps,
            .message = event.message,
        });
    }

  private:
    BackupActionExecutionContext& context_;
};

} // namespace

BackupActionExecutor::BackupActionExecutor(
    IBackupRunActionHandler& action_handler,
    btrfsbackup::backup::transfer::IAsyncTransferPipeline& transfer_pipeline,
    const ISafeDirectoryRootFactory& safe_directories
)
    : action_handler_(action_handler), transfer_coordinator_(transfer_pipeline, safe_directories) {
}

BackupActionExecutionResult BackupActionExecutor::execute(
    const BackupRunAction& action,
    BackupActionExecutionContext& context
) {
    return std::visit([&](const auto& typed_action) -> BackupActionExecutionResult {
        using Action = std::decay_t<decltype(typed_action)>;
        if constexpr (std::is_same_v<Action, SendReceiveAction>) {
            return execute_transfer(typed_action, context);
        } else {
            return execute_short_action(action, context);
        }
    },
                      action);
}

BackupActionExecutionResult BackupActionExecutor::execute_transfer(
    const SendReceiveAction& action,
    BackupActionExecutionContext& context
) {
    BackupTransferEventAdapter transfer_events(context);
    const btrfsbackup::backup::transfer::TransferResult result = transfer_coordinator_.execute(
        action,
        context.plan.target_mount_point,
        transfer_events,
        context.cancellation
    );
    return {
        .cancelled = result.cancelled,
        .bytes_transferred = result.bytes_transferred,
        .cancellation_diagnostics = result.cancelled
            ? std::format(
                  "Transfer cancelled. Producer exit code: {}; diagnostics: {}. Consumer exit code: {}; diagnostics: {}.",
                  result.producer.exit_code().value_or(-1),
                  result.producer.diagnostics(),
                  result.consumer.exit_code().value_or(-1),
                  result.consumer.diagnostics()
              )
            : "",
    };
}

BackupActionExecutionResult BackupActionExecutor::execute_short_action(
    const BackupRunAction& action,
    BackupActionExecutionContext& context
) {
    action_handler_.handle(action, context.plan, context.cancellation);
    return {};
}

} // namespace btrfsbackup::backup::execution
