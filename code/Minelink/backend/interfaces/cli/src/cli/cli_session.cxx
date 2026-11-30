// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file cli_session.cxx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/28 17:15
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
module cli;

import net;
import std;
import bot;
import world;
import protocol;

namespace minelink::cli {

    CommandSession::CommandSession(std::unique_ptr<bot::Bot> bot)
        : bot_(std::move(bot)) {}

    CommandSession::~CommandSession() = default;

    std::unique_ptr<CommandSession> CommandSession::open(
        const CommonArgs& args, std::chrono::milliseconds ioTimeout, std::uint8_t viewDistance
    ) {
        // 建连超时独立给 5s：ioTimeout 只用于持续的读超时（决定主循环唤醒频率），
        // 拿它当连接超时在远程服务器/慢 DNS 上会直接失败。
        bot::BotConfig config{
            .host           = args.host,
            .port           = args.port,
            .username       = args.username,
            .protocol       = args.protocol.value_or(protocol::v1_20_4::protocol_version),
            .viewDistance   = viewDistance,
            .connectTimeout = std::chrono::milliseconds{5000},
            .ioTimeout      = ioTimeout,
            .dumpPackets    = args.dumpPackets,
        };

        auto bot = bot::Bot::open(config);
        if (!bot) return nullptr;

        return std::unique_ptr<CommandSession>{new CommandSession{std::move(bot)}};
    }

    bool CommandSession::start() { return bot_->start(); }

    bool CommandSession::pump() { return bot_->tick(); }

    bool CommandSession::waitFor(protocol::SessionPhase target, std::chrono::seconds limit) {
        return bot_->waitFor(target, limit);
    }

    bool CommandSession::waitForJoined(std::chrono::seconds limit) {
        return bot_->waitForJoined(limit);
    }

}  // namespace minelink::cli
