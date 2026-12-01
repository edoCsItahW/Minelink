// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file bookkeeping.cpp
 * @author edocsitahw
 * @version 1.0
 * @date 2026/12/01
 * @brief Step 6 单测：Runtime 的账目（容量、未知 id、计数器、空循环）。
 * @details 这些用例全部**不建连**，所以能在 CI 里裸跑：
 *          容量守卫必须在 `Bot::open` 之前生效（否则 `--count 100000` 会先耗尽 fd 再报错）；
 *          未知 id 的查询/操作必须安全返回而不是抛；空池的 `pollOnce/run` 必须立刻返回而不是空转。
 * @note 真正的网络路径（spawn→登录→tick）依赖真实 TCP，属于 Mock 服务器的集成测试，
 *       不放这里；`Runtime` 目前直接调 `bot::Bot::open`，无法注入假 Bot（见审查 P1-5）。
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
#include <gtest/gtest.h>

import std;
import bot;
import runtime;

namespace {

using namespace minelink;
using namespace minelink::runtime;
using namespace std::chrono_literals;

TEST(RuntimeSpawn, CapacityGuardRunsBeforeConnecting) {
    // maxBots = 0 时，spawn 必须在建连之前就被挡下：既不能返回 id，也不能留下 Slot。
    Runtime runtime{RuntimeConfig{.maxBots = 0}};

    const auto result = runtime.spawn(bot::BotConfig{});

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), SpawnError::TooManyBots);
    EXPECT_EQ(runtime.active(), 0u);
    EXPECT_TRUE(runtime.snapshots().empty());
}

TEST(RuntimeQuery, UnknownIdIsRejected) {
    Runtime runtime{RuntimeConfig{.maxBots = 0}};

    EXPECT_FALSE(runtime.snapshot(42).has_value());
    EXPECT_FALSE(runtime.stop(42));
    EXPECT_FALSE(runtime.start(42));
}

TEST(RuntimeQuery, CountersStartAtZero) {
    Runtime runtime{RuntimeConfig{.maxBots = 0}};

    EXPECT_EQ(runtime.ticks(), 0u);
    EXPECT_EQ(runtime.lastTickCost(), 0ms);
    EXPECT_EQ(runtime.active(), 0u);
}

TEST(RuntimeConfig, DefaultsMatchDesign) {
    // 50ms = MC 的 20 tps；改这个值等于改物理步长，必须是有意为之。
    const RuntimeConfig config{};

    EXPECT_EQ(config.tickInterval, 50ms);
    EXPECT_EQ(config.maxRestarts, 3u);
    EXPECT_EQ(config.maxBots, 128u);
}

TEST(RuntimeLoop, ZeroDurationReturnsImmediately) {
    Runtime runtime{RuntimeConfig{.maxBots = 0}};

    const auto started = std::chrono::steady_clock::now();
    runtime.run(0ms);
    const auto elapsed = std::chrono::steady_clock::now() - started;

    EXPECT_LT(elapsed, 50ms);
    EXPECT_EQ(runtime.ticks(), 0u);
}

TEST(RuntimeLoop, PollOnceDoesNotTickBeforeInterval) {
    // tickInterval 设成 1 小时：无论 pollOnce 怎么跑，都不该推进 tick 计数。
    RuntimeConfig config{};
    config.tickInterval = 1h;
    config.ioWaitBudget = 1ms;

    Runtime runtime{config};

    for (int i = 0; i < 3; ++i) runtime.pollOnce();

    EXPECT_EQ(runtime.ticks(), 0u);
}

TEST(RuntimeLoop, PollOnceOnEmptyPoolDoesNotSpin) {
    // 没有 Bot 时只能睡到下一个 tick 边界，不能忙等占满一个核。
    RuntimeConfig config{};
    config.ioWaitBudget = 1ms;

    Runtime runtime{config};

    const auto started = std::chrono::steady_clock::now();
    for (int i = 0; i < 5; ++i) runtime.pollOnce();
    const auto elapsed = std::chrono::steady_clock::now() - started;

    EXPECT_LT(elapsed, 100ms);
}

TEST(RuntimeLifecycle, StopAllOnEmptyRuntimeIsHarmless) {
    Runtime runtime{RuntimeConfig{.maxBots = 0}};

    runtime.stopAll();

    EXPECT_EQ(runtime.active(), 0u);
    EXPECT_TRUE(runtime.snapshots().empty());
}

}  // namespace
