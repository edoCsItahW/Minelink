// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file bot.cxx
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

        std::unique_ptr<CommandSession> openJoined(const CommonArgs& args) {
            auto session = CommandSession::open(args, std::chrono::milliseconds{loop_tick_ms});

            if (!session) {
                std::println(std::cerr, "连接失败: {}:{}", args.host, args.port);

                return nullptr;
            }

            if (!session->start()
                || !session->waitFor(protocol::SessionPhase::Play, std::chrono::seconds{15})) {
                std::println(
                    std::cerr, "未能进入 Play: {}", enumName(session->session().failure())
                );

                return nullptr;
            }

            // `Play` 只代表 Configuration 的 finish 完成；Join Game（0x29）可能还在路上，
            // 此时发动作会被服务端忽略。
            if (!session->waitForJoined(std::chrono::seconds{15})) {
                std::println(
                    std::cerr, "未等到 Join Game: {}", enumName(session->session().failure())
                );

                return nullptr;
            }

            return session;
        }

    }  // namespace

    int runCmd(const BotSayCmd& command) {
        auto session = openJoined(command);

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

    int runCmd(const BotGotoCmd& command) {
        auto session = openJoined(command);
        if (!session) return 1;

        const bool ok = session->bot().gotoBlock(
            bot::BlockPos{command.x, command.y, command.z},
            std::chrono::seconds{command.timeoutSeconds}
        );

        const auto pos = session->bot().position();

        std::println(
            "goto ({}, {}, {}) {}，最终位置 ({:.2f}, {:.2f}, {:.2f})", command.x, command.y,
            command.z, ok ? "到达" : "超时", pos.x, pos.y, pos.z
        );

        return ok ? 0 : 1;
    }

    int runCmd(const BotDigCmd& command) {
        if (command.face < 0 || command.face > 5) {
            std::println(std::cerr, "face 必须在 0..5: {}", command.face);

            return 2;
        }

        auto session = openJoined(command);
        if (!session) return 1;

        const bool ok = session->bot().dig(
            bot::BlockPos{command.x, command.y, command.z}, static_cast<std::int8_t>(command.face),
            std::chrono::milliseconds{command.timeoutSeconds * 1000}
        );

        std::println("dig ({}, {}, {}) {}", command.x, command.y, command.z, ok ? "完成" : "失败");

        return ok ? 0 : 1;
    }

    int runCmd(const BotPlaceCmd& command) {
        if (command.face < 0 || command.face > 5) {
            std::println(std::cerr, "face 必须在 0..5: {}", command.face);

            return 2;
        }

        if (command.slot < -1 || command.slot > 8) {
            std::println(std::cerr, "slot 必须是 -1 或 0..8: {}", command.slot);

            return 2;
        }

        auto session = openJoined(command);
        if (!session) return 1;

        // 返回 true 只代表包发出去了：背包为空或不可放置时服务器会拒绝。
        const bool ok = session->bot().place(
            bot::BlockPos{command.x, command.y, command.z}, static_cast<std::int8_t>(command.face),
            command.slot
        );

        std::println("place {}（服务器可能拒绝：背包为空/不可放置）", ok ? "已发送" : "发送失败");

        return ok ? 0 : 1;
    }

    int runCmd(const BotLookCmd& command) {
        auto session = openJoined(command);
        if (!session) return 1;

        const bool ok =
            session->bot().look(static_cast<float>(command.yaw), static_cast<float>(command.pitch));

        std::println("look yaw={} pitch={} {}", command.yaw, command.pitch, ok ? "已发送" : "失败");

        return ok ? 0 : 1;
    }

    int runCmd(const BotJumpCmd& command) {
        auto session = openJoined(command);
        if (!session) return 1;

        const bool ok = session->bot().jump();

        // 跳跃靠后续位置包体现：让 0.5s 的 tick 把这几个位置包发出去。
        for (int i = 0; i < 25; ++i)
            if (!session->pump()) break;

        std::println("jump {}", ok ? "已起跳" : "失败（不在地面/未进 Play）");

        return ok ? 0 : 1;
    }

}  // namespace minelink::cli
