// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include <core/Cancellation.hpp>

#include <utility>

namespace btrfsbackup {

void CancellationToken::request_cancel(std::string reason) {
    {
        const std::lock_guard lock(reason_mutex_);
        if (reason_.has_value()) {
            return;
        }
        reason_ = std::move(reason);
    }
    source_.request_stop();
}

std::string CancellationToken::reason() const {
    const std::lock_guard lock(reason_mutex_);
    return reason_.value_or("No cancellation reason was recorded.");
}

bool CancellationToken::cancellation_requested() const noexcept {
    return source_.stop_requested();
}

std::stop_token CancellationToken::stop_token() const noexcept {
    return source_.get_token();
}

} // namespace btrfsbackup
