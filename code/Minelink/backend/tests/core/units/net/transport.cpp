// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file transport.cpp
 * @author edocsitahw
 * @version 1.0
 * @date 2026/12/01
 * @brief Step 6 单测：`IConnection` 的默认实现（readExact / nativeHandle / shutdownSend）。
 * @details 这些默认实现被所有连接实现共享，写错的影响面比单个 socket 大：
 *          - `readExact` 必须在**短读**时继续读，否则半帧就丢；
 *          - 读到 0 字节必须判失败，否则 EOF 会变成死循环（这个循环没有超时）；
 *          - `nativeHandle` 默认必须是 -1，`runtime` 靠它判断"这个连接能不能 poll"。
 * @note 用可编程的假连接驱动，不建真实 socket：要测的是**基类循环逻辑**，不是 TCP。
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
#include <gtest/gtest.h>

import std;
import base;
import net;

namespace {

using namespace minelink;
using namespace minelink::net;

/// @brief 按脚本返回"本次读到的字节数"的假连接。
/// @details 脚本元素既可以是成功读到的长度，也可以是错误；脚本耗尽后按对端关闭处理。
class ScriptedConnection final : public IConnection {
public:
    using Step = std::expected<std::size_t, NetError>;

    ScriptedConnection() = default;

    explicit ScriptedConnection(std::vector<Step> script) : script_(std::move(script)) {}

    std::expected<std::size_t, NetError> readSome(std::span<std::byte> out) override {
        if (cursor_ >= script_.size()) return std::unexpected{NetError::Closed};

        const Step step = script_[cursor_++];

        // 脚本写错了（要求读的比缓冲区还多）就报 Io，而不是越界写。
        if (step && *step > out.size()) return std::unexpected{NetError::Io};

        if (step) std::ranges::fill(out.first(*step), std::byte{0x2A});

        return step;
    }

    bool writeAll(std::span<const std::byte>) override { return true; }

    bool discard(std::size_t) override { return true; }

    void close() noexcept override { ++closed_; }

    [[nodiscard]] int closed() const noexcept { return closed_; }

private:
    std::vector<Step> script_{};
    std::size_t       cursor_{0};
    int               closed_{0};
};

TEST(NetTransport, ReadExactAssemblesPartialReads) {
    // 6 字节分 3 次到齐（1+2+3）：短读必须继续读，不能只读一次就返回。
    ScriptedConnection connection{std::vector<ScriptedConnection::Step>{
        std::size_t{1}, std::size_t{2}, std::size_t{3}
    }};

    std::array<std::byte, 6> buffer{};

    ASSERT_TRUE(connection.readExact(buffer));
    EXPECT_TRUE(std::ranges::all_of(buffer, [](std::byte value) { return value == std::byte{0x2A}; }));
}

TEST(NetTransport, ReadExactStopsOnZeroLengthRead) {
    // 0 字节 = 对端关闭；若继续循环就是死循环（readExact 没有超时）。
    ScriptedConnection connection{std::vector<ScriptedConnection::Step>{std::size_t{0}}};

    std::array<std::byte, 4> buffer{};

    EXPECT_FALSE(connection.readExact(buffer));
}

TEST(NetTransport, ReadExactStopsOnError) {
    ScriptedConnection connection{std::vector<ScriptedConnection::Step>{
        std::size_t{2}, std::unexpected{NetError::Timeout}
    }};

    std::array<std::byte, 4> buffer{};

    EXPECT_FALSE(connection.readExact(buffer));
}

TEST(NetTransport, ReadExactOnEmptySpanDoesNotRead) {
    // 空 span 是合法的"读 0 字节"，必须直接成功，不能去碰底层连接。
    ScriptedConnection connection{std::vector<ScriptedConnection::Step>{
        std::unexpected{NetError::Closed}
    }};

    EXPECT_TRUE(connection.readExact(std::span<std::byte>{}));
}

TEST(NetTransport, DefaultNativeHandleIsMinusOne) {
    // runtime 用 -1 判定"不可 poll"；默认值改错会让运行时把无效句柄塞进 WSAPoll。
    ScriptedConnection connection{};

    EXPECT_EQ(connection.nativeHandle(), -1);
}

TEST(NetTransport, DefaultShutdownSendIsNoop) {
    ScriptedConnection connection{};

    EXPECT_NO_THROW(connection.shutdownSend());
    EXPECT_EQ(connection.closed(), 0);
}

}  // namespace
