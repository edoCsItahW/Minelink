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
import utils;
import :args;
import runtime;
import protocol;
import :cli_session;
import :cli_commands;

namespace minelink::cli {

    namespace {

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

        bot::BotConfig makeBotConfig(
            const CommonArgs& args, std::string username, int viewDistance, int ioTimeoutMs
        ) {
            return bot::BotConfig{
                .host           = args.host,
                .port           = args.port,
                .username       = std::move(username),
                .protocol       = args.protocol.value_or(protocol::v1_20_4::protocol_version),
                .viewDistance   = static_cast<std::uint8_t>(std::clamp(viewDistance, 2, 32)),
                .connectTimeout = std::chrono::milliseconds{5000},
                .ioTimeout      = std::chrono::milliseconds{std::clamp(ioTimeoutMs, 1, 200)},
                .dumpPackets    = args.dumpPackets,
            };
        }

        void printSnapshots(const std::vector<runtime::BotSnapshot>& snapshots) {
            std::println(
                "{:>4}  {:<16} {:<11} {:>3} {:>5} {:>8} {:>8} {:>8}  {}", "id", "user", "state",
                "up", "rst", "x", "y", "z", "chunks"
            );

            for (const auto& s : snapshots) {
                std::println(
                    "{:>4}  {:<16} {:<11} {:>3} {:>5} {:>8.1f} {:>8.1f} {:>8.1f}  {}", s.id,
                    s.username, enumName(s.lifecycle), s.joined ? "yes" : "-", s.restarts, s.x, s.y,
                    s.z, s.chunks
                );
            }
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

    int runCmd(const BotSpawnCmd& command) {
        if (command.count <= 0) {
            std::println(std::cerr, "count 必须 > 0: {}", command.count);

            return 2;
        }

        runtime::RuntimeConfig config{};

        if (command.count <= 0 || command.count > 500) {
            std::println(std::cerr, "count 必须在 1..500: {}", command.count);

            return 2;
        }

        config.maxBots = std::min<std::size_t>(static_cast<std::size_t>(command.count) + 8, 512);

        runtime::Runtime runtime{config};

        for (int i = 0; i < command.count; ++i) {
            auto spawned = runtime.spawn(
                makeBotConfig(
                    command, command.prefix + std::to_string(i), command.viewDistance,
                    command.ioTimeoutMs
                )
            );

            if (!spawned) {
                std::println(
                    std::cerr, "spawn #{} 失败: {}", i,
                    spawned.error() == runtime::SpawnError::TooManyBots ? "容量不足" : "建连失败"
                );

                runtime.stopAll();

                return 1;
            }
        }

        const auto started    = std::chrono::steady_clock::now();
        const auto deadline   = started + std::chrono::seconds{command.seconds};
        const auto period     = std::chrono::seconds{std::max(command.reportSeconds, 1)};
        auto       nextReport = started;

        while (std::chrono::steady_clock::now() < deadline && runtime.active() != 0) {
            runtime.pollOnce();

            if (std::chrono::steady_clock::now() >= nextReport) {
                printSnapshots(runtime.snapshots());
                std::println(
                    "ticks={} lastTick={}ms active={}", runtime.ticks(),
                    runtime.lastTickCost().count(), runtime.active()
                );

                nextReport += period;
            }
        }

        runtime.stopAll();
        printSnapshots(runtime.snapshots());

        return 0;
    }

        int runCmd(const BotShellCmd& command) {
        runtime::RuntimeConfig config{};
        config.maxBots = 512;

        runtime::Runtime runtime{config};

        for (int i = 0; i < command.count; ++i)
            (void)runtime.spawn(
                makeBotConfig(
                    command, "MineLinkBot" + std::to_string(i), command.viewDistance,
                    command.ioTimeoutMs
                )
            );

        std::string line;

        while (true) {
            std::print("bot> ");

            if (!std::getline(std::cin, line)) break;

            std::istringstream in{line};
            std::string        verb;
            in >> verb;

            if (verb.empty()) continue;
            if (verb == "quit" || verb == "exit") break;

            if (verb == "list") {
                printSnapshots(runtime.snapshots());

                continue;
            }

            if (verb == "state") {
                runtime::BotId id{};
                if (!(in >> id)) { std::println(std::cerr, "用法: state <id>"); continue; }

                if (const auto snapshot = runtime.snapshot(id))
                    std::println(
                        "id={} user={} state={} phase={} failure={} joined={} chunks={}",
                        snapshot->id, snapshot->username, enumName(snapshot->lifecycle),
                        enumName(snapshot->phase), enumName(snapshot->failure),
                        snapshot->joined, snapshot->chunks
                    );
                else
                    std::println(std::cerr, "没有 id={} 的 Bot", id);

                continue;
            }

            if (verb == "stop") {
                runtime::BotId id{};
                if (!(in >> id)) { std::println(std::cerr, "用法: stop <id>"); continue; }

                std::println("stop {}: {}", id, runtime.stop(id) ? "已停止" : "未找到/已停止");

                continue;
            }

            if (verb == "start") {
                runtime::BotId id{};
                if (!(in >> id)) { std::println(std::cerr, "用法: start <id>"); continue; }

                std::println("start {}: {}", id, runtime.start(id) ? "已拉起" : "状态不允许");

                continue;
            }

            if (verb == "spawn") {
                int count = 1;
                in >> count;

                for (int i = 0; i < count; ++i)
                    (void)runtime.spawn(
                        makeBotConfig(
                            command, "MineLinkBot" + std::to_string(runtime.snapshots().size() + i),
                            command.viewDistance, command.ioTimeoutMs
                        )
                    );

                continue;
            }

            if (verb == "tick") {  // 手工推进一轮（手工调试时把数据读进来）
                runtime.pollOnce();

                continue;
            }

            std::println(std::cerr, "未知命令: {}（list/state/stop/start/spawn/tick/quit）", verb);
        }

        runtime.stopAll();

        return 0;
    }

}  // namespace minelink::cli
