// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file async.cxx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/17 12:12
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
module cli;

import std;

namespace minelink::cli {

    namespace {

        /// @brief `async` 的摘要。字段名即 JSON 键名，所以**不需要注解**。
        struct AsyncSummary {
            std::string host;
            std::string username;
            std::string dimension;
            std::string phase;
            std::string failure;
            int         seconds{};
            std::uint64_t received{};
            std::uint64_t dispatched{};
            std::uint64_t ignored{};
            std::uint64_t chunks{};
            std::uint64_t failedChunks{};
            double      x{};
            double      y{};
            double      z{};
            std::int32_t health{};
            std::int32_t food{};
        };

        [[nodiscard]] AsyncSummary summarize(
            const AsyncCmd& command, const CommandSession& session, int seconds
        ) {
            const auto& player = session.session().player();

            std::uint64_t received = 0;

            for (auto count : session.session().packetCounts()) received += count;

            return AsyncSummary{
                .host         = command.host,
                .username     = command.username,
                .dimension    = std::string{session.session().dimensionType()},
                .phase        = std::string{enumName(session.session().phase())},
                .failure      = std::string{enumName(session.session().failure())},
                .seconds      = seconds,
                .received     = received,
                .dispatched   = session.session().dispatchedPackets(),
                .ignored      = session.session().ignoredPackets(),
                .chunks       = session.world().chunkCount(),
                .failedChunks = session.world().failedChunks(),
                .x            = player.x,
                .y            = player.y,
                .z            = player.z,
                .health       = player.health,
                .food         = player.food,
            };
        }

        void printText(const AsyncSummary& summary) {
            std::println(
                "host={} user={} dimension={} phase={} failure={}", summary.host, summary.username,
                summary.dimension, summary.phase, summary.failure
            );
            std::println(
                "pos=({:.1f}, {:.1f}, {:.1f}) health={} food={}", summary.x, summary.y, summary.z,
                summary.health, summary.food
            );
            std::println(
                "chunks={} failed={} dispatched={} ignored={}", summary.chunks, summary.failedChunks,
                summary.dispatched, summary.ignored
            );
        }

    }  // namespace

    int runCmd(const AsyncCmd& command) {
        auto session = CommandSession::open(command, std::chrono::milliseconds(20));

        if (!session) {
            std::println(std::cerr, "连接失败: {}:{}", command.host, command.port);

            return 1;
        }

        if (!session->start()) {
            std::println(std::cerr, "开局失败: {}", enumName(session->session().failure()));

            return 1;
        }

        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(command.seconds);

        while (std::chrono::steady_clock::now() < deadline) {
            if (!session->pump()) break;

            if (!session->session().checkAlive(std::chrono::steady_clock::now())) break;

            (void)session->evictIfDue(command.viewDistance + 1);
        }

        const AsyncSummary summary = summarize(command, *session, command.seconds);

        if (command.json)
            std::println("{}", toJson(summary).toString(2));
        else
            printText(summary);

        return session->session().failure() == protocol::SessionFailure::None ? 0 : 1;
    }

}  // namespace minelink::cli
