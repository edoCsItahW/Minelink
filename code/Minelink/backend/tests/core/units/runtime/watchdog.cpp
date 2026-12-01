// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file watchdog.cpp
 * @author edocsitahw
 * @version 1.0
 * @date 2026/12/01
 * @brief Step 6 单测：重启策略（指数退避 / 上限 / 恢复清零）。
 * @details `Watchdog` 不碰网络，所以能被单测固定住。它一旦写错，现场表现是二选一：
 *          **雪崩重启**（一群 Bot 同时重连把服务器打挂）或 **永远不重启**（运维看到"全掉线"）。
 *          用例只断言外部可观察的策略（退避序列、放弃时机、计数），不关心内部怎么算。
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
#include <gtest/gtest.h>

import std;
import runtime;

namespace {

using namespace minelink::runtime;
using namespace std::chrono_literals;

TEST(RuntimeWatchdog, FirstFailureUsesBaseBackoff) {
    const Watchdog watchdog{3, 2000ms};
    std::uint32_t  restarts = 0;

    const auto backoff = watchdog.onFailure(restarts);

    ASSERT_TRUE(backoff.has_value());
    EXPECT_EQ(*backoff, 2000ms);
    EXPECT_EQ(restarts, 1u);
}

TEST(RuntimeWatchdog, BackoffDoublesPerFailure) {
    const Watchdog watchdog{6, 2000ms};
    std::uint32_t  restarts = 0;

    EXPECT_EQ(watchdog.onFailure(restarts).value_or(0ms), 2000ms);
    EXPECT_EQ(watchdog.onFailure(restarts).value_or(0ms), 4000ms);
    EXPECT_EQ(watchdog.onFailure(restarts).value_or(0ms), 8000ms);
    EXPECT_EQ(restarts, 3u);
}

TEST(RuntimeWatchdog, BackoffIsCappedAtOneMinute) {
    // 基数 2s、上限 60s：2,4,8,16,32 之后撞上限，不能无限翻倍。
    const Watchdog watchdog{10, 2000ms};
    std::uint32_t  restarts = 0;

    for (int i = 0; i < 5; ++i) (void)watchdog.onFailure(restarts);

    for (int i = 0; i < 3; ++i) EXPECT_EQ(watchdog.onFailure(restarts).value_or(0ms), 60'000ms);
}

TEST(RuntimeWatchdog, GivesUpAfterMaxRestarts) {
    const Watchdog watchdog{2, 1000ms};
    std::uint32_t  restarts = 0;

    EXPECT_TRUE(watchdog.onFailure(restarts).has_value());
    EXPECT_TRUE(watchdog.onFailure(restarts).has_value());
    EXPECT_FALSE(watchdog.onFailure(restarts).has_value());

    // 放弃后计数不得继续累加，否则运维看到的 restarts 会无限涨。
    EXPECT_EQ(restarts, 2u);
}

TEST(RuntimeWatchdog, ZeroMaxRestartsNeverRetries) {
    const Watchdog watchdog{0, 1000ms};
    std::uint32_t  restarts = 0;

    EXPECT_FALSE(watchdog.onFailure(restarts).has_value());
    EXPECT_EQ(restarts, 0u);
    EXPECT_EQ(watchdog.maxRestarts(), 0u);
}

TEST(RuntimeWatchdog, RecoveredClearsCounter) {
    std::uint32_t restarts = 5;

    Watchdog::onRecovered(restarts);

    EXPECT_EQ(restarts, 0u);

    // 清零后再失败应回到基数，而不是接着上次的指数。
    const Watchdog watchdog{3, 1000ms};
    EXPECT_EQ(watchdog.onFailure(restarts).value_or(0ms), 1000ms);
}

}  // namespace
