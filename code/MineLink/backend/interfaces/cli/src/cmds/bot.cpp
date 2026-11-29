// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file bot.cpp
 * @author edocsitahw
 * @version 2.0
 * @date 2026/11/26
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
module cli;

import std;
import protocol;
import utils;
import :args;
import :cli_commands;
import :cli_session;

namespace minelink::cli {

    /// @brief 用 `pump()` 的 IO 超时代替 `sleep`：等待期间仍然在处理入站包。
    namespace {

        /// @brief 与 `CommandSession::open` 里给的 ioTimeout 对应（20ms 一轮）。
        inline constexpr int loop_tick_ms = 20;

        void idle(CommandSession& session, int milliseconds) {
            const int rounds = milliseconds / loop_tick_ms;

            for (int i = 0; i < rounds; ++i)
                if (!session.pump()) return;
        }

    }  // namespace

    int runCmd(const BotSayCmd& command) {
        if (command.message.empty()) {
            std::println(std::cerr, "消息为空");

            return 2;
        }

        auto session = CommandSession::open(command, std::chrono::milliseconds(loop_tick_ms));

        if (!session) {
            std::println(std::cerr, "连接失败: {}:{}", command.host, command.port);

            return 1;
        }

        if (!session->start()
            || !session->waitFor(protocol::SessionPhase::Play, std::chrono::seconds(15)))
        {
            std::println(std::cerr, "未能进入 Play: {}", enumName(session->session().failure()));

            return 1;
        }

        // `Play` 只代表 Configuration 的 finish 完成；Join Game（0x29）可能还在路上，
        // 此时发聊天会被服务端当作"玩家还没 join"忽略。
        if (!session->waitForJoined(std::chrono::seconds(15))) {
            std::println(
                std::cerr, "未等到 Join Game: {}", enumName(session->session().failure())
            );

            return 1;
        }

        const int repeat = command.repeat > 0 ? command.repeat : 1;

        for (int i = 0; i < repeat; ++i) {
            if (!session->session().say(command.message)) {
                std::println(
                    std::cerr, "发送失败（phase={} failure={}）",
                    enumName(session->session().phase()), enumName(session->session().failure())
                );

                return 1;
            }

            if (i + 1 < repeat) idle(*session, command.intervalMs);
        }

        std::println("已发送 {} 条消息", repeat);

        return 0;
    }

}  // namespace minelink::cli
