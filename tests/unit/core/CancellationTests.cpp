// SPDX-FileCopyrightText: 2026 Kamil Piwowarski <kapiwko@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <atomic>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

#include <core/Cancellation.hpp>

#include "support/TestHelpers.hpp"

namespace {

void test_callbacks_observe_the_first_reason() {
    btrfsbackup::CancellationToken cancellation;
    std::string observed_reason;
    const std::stop_callback callback(cancellation.stop_token(), [&] {
        observed_reason = cancellation.reason();
    });
    cancellation.request_cancel("Received SIGTERM from PID 1.");
    cancellation.request_cancel("Another cancellation request.");
    test_helpers::expect_eq("callback reason", observed_reason, "Received SIGTERM from PID 1.");
    test_helpers::expect_eq("first reason retained", cancellation.reason(), observed_reason);
}

void test_concurrent_requests_keep_one_reason() {
    btrfsbackup::CancellationToken cancellation;
    std::atomic<int> callbacks = 0;
    std::string observed_reason;
    const std::stop_callback callback(cancellation.stop_token(), [&] {
        observed_reason = cancellation.reason();
        ++callbacks;
    });
    std::vector<std::jthread> workers;
    for (int i = 0; i < 16; ++i) {
        workers.emplace_back([&, i] { cancellation.request_cancel("request " + std::to_string(i)); });
    }
    workers.clear();
    test_helpers::expect_eq("callback called once", std::to_string(callbacks.load()), "1");
    test_helpers::expect_contains("recorded requester", observed_reason, "request ");
    test_helpers::expect_eq("concurrent reason retained", cancellation.reason(), observed_reason);
}

} // namespace

int main() {
    test_callbacks_observe_the_first_reason();
    test_concurrent_requests_keep_one_reason();
    return test_helpers::finish("cancellation reason tests");
}
