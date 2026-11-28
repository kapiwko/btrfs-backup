// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <mutex>
#include <optional>
#include <stop_token>
#include <string>

namespace btrfsbackup {

class CancellationToken {
  public:
    CancellationToken() = default;
    CancellationToken(const CancellationToken&) = delete;
    CancellationToken& operator=(const CancellationToken&) = delete;

    void request_cancel(std::string reason = "Cancellation requested without a recorded reason.");
    [[nodiscard]] std::string reason() const;
    [[nodiscard]] bool cancellation_requested() const noexcept;
    [[nodiscard]] std::stop_token stop_token() const noexcept;

  private:
    std::stop_source source_;
    mutable std::mutex reason_mutex_;
    std::optional<std::string> reason_;
};

} // namespace btrfsbackup
