// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file cli_session.cpp 
 * @author edocsitahw 
 * @version 1.1
 * @date 2026/11/28 17:15
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
module cli;

import net;
import std;
import world;
import protocol;

namespace minelink::cli {

    CommandSession::CommandSession(
        std::unique_ptr<net::IConnection> connection, protocol::LoginOptions options
    )
        : connection_(std::move(connection))
        , session_(*connection_, std::move(options)) {
        wireWorld();
    }

    std::unique_ptr<CommandSession> CommandSession::open(
        const CommonArgs& args, std::chrono::milliseconds ioTimeout
    ) {
        const net::Endpoint endpoint{args.host, args.port};

        // 连接超时独立给 5s：原来 `ioTimeout * 50` 在 ioTimeout=20ms 时只有 1s，
        // 远程服务器/慢 DNS 基本连不上。ioTimeout 只用于持续的读超时（决定主循环唤醒频率）。
        auto connection = net::connectTcp(endpoint, std::chrono::seconds{5}, ioTimeout);

        if (!connection) return nullptr;

        protocol::LoginOptions options{
            .host         = args.host,
            .port         = args.port,
            .username     = args.username,
            .protocol     = args.protocol.value_or(protocol::v1_20_4::protocol_version),
            .dumpPackets  = args.dumpPackets,
        };

        return std::unique_ptr<CommandSession>{
            new CommandSession{std::move(*connection), std::move(options)}
        };
    }

    void CommandSession::wireWorld() {
        // Join Game 到达时维度才确定；必须在第一帧 chunk 之前切换。
        session_.setEventHandler([this](protocol::SessionEvent event) {
            if (event == protocol::SessionEvent::Joined) {
                joined_ = true;
                world_.setDimension(world::dimensionFor(session_.dimensionType()));
            }
        });

        session_.setPacketHandler([this](std::int32_t rawId, std::span<const std::byte> body) {
            // 只接世界相关的四类包；其余（音效/实体/计分板…）由驱动层计入 ignored。
            const auto id = protocol::v1_20_4::asId<protocol::v1_20_4::play_s2c>(rawId);

            if (!id) return;

            switch (*id) {
                case protocol::v1_20_4::play_s2c::map_chunk:
                    (void)world_.applyChunk(body);
                    break;

                case protocol::v1_20_4::play_s2c::block_change:
                    (void)world_.applyBlockChange(body);
                    break;

                case protocol::v1_20_4::play_s2c::multi_block_change:
                    (void)world_.applyMultiBlockChange(body);
                    break;

                case protocol::v1_20_4::play_s2c::update_light:
                    (void)world_.applyLight(body);
                    break;

                default: break;
            }
        });
    }

    bool CommandSession::start() { return session_.start(); }

    bool CommandSession::pump() { return session_.pump(); }

    bool CommandSession::waitFor(protocol::SessionPhase target, std::chrono::seconds limit) {
        const auto deadline = std::chrono::steady_clock::now() + limit;

        while (std::chrono::steady_clock::now() < deadline) {
            if (!pump()) return false;

            if (session_.phase() == target) return true;

            if (session_.phase() == protocol::SessionPhase::Closed) return false;
        }

        return session_.phase() == target;
    }

    bool CommandSession::waitForJoined(std::chrono::seconds limit) {
        if (joined_) return true;

        const auto deadline = std::chrono::steady_clock::now() + limit;

        while (!joined_ && std::chrono::steady_clock::now() < deadline) {
            if (!pump()) return false;

            if (session_.phase() == protocol::SessionPhase::Closed) return false;
        }

        return joined_;
    }

    protocol::LoginSession& CommandSession::session() noexcept { return session_; }

    const protocol::LoginSession& CommandSession::session() const noexcept { return session_; }

    world::WorldModel& CommandSession::world() noexcept { return world_; }

    const world::WorldModel& CommandSession::world() const noexcept { return world_; }

    std::int32_t CommandSession::chunkX() const noexcept {
        // 必须先算浮点再 floor：`static_cast<int32_t>(-0.5)` 会向 0 截断成 0，
        // 而 -0.5 属于 chunk -1。先截断再除是 chunk 坐标出错的经典来源。
        return static_cast<std::int32_t>(
            std::floor(session_.player().x / static_cast<double>(world::section_size))
        );
    }

    std::int32_t CommandSession::chunkZ() const noexcept {
        return static_cast<std::int32_t>(
            std::floor(session_.player().z / static_cast<double>(world::section_size))
        );
    }

    std::size_t CommandSession::evictIfDue(std::int32_t radius) {
        // 没收到过位置包时 player().x/z 还是 0：此时按"离原点太远"淘汰会把
        // 刚到达的出生点 chunk 全删掉，而服务端不会补发。
        if (!session_.player().hasPosition) return 0;

        const auto now = std::chrono::steady_clock::now();

        if (now - lastEvict_ < std::chrono::seconds(2)) return 0;

        lastEvict_ = now;

        return world_.evictOutside(chunkX(), chunkZ(), radius);
    }

}
