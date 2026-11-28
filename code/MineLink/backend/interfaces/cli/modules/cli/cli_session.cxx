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
 * @date 2026/11/28 17:13
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module cli:cli_session;

import std;
import net;
import world;
import protocol;
import :cli_commands;

export namespace minelink::cli {

    class CommandSession {
    public:
        [[nodiscard]] static std::unique_ptr<CommandSession> open(
            const CommonArgs& args, std::chrono::milliseconds ioTimeout
        );

        [[nodiscard]] bool start();

        [[nodiscard]] bool pump();

        [[nodiscard]] bool waitFor(protocol::SessionPhase target, std::chrono::seconds limit);

        /// @brief 等到 Join Game 到达（`waitFor(Play)` 只保证 Configuration 结束，
        ///        Join Game 可能还在路上，此时发聊天会被服务端忽略）。
        [[nodiscard]] bool waitForJoined(std::chrono::seconds limit);

        /// @brief 可变访问（驱动循环用）。
        [[nodiscard]] protocol::LoginSession& session() noexcept;

        /// @brief 只读访问（摘要/输出等格式化路径用）。
        [[nodiscard]] const protocol::LoginSession& session() const noexcept;

        /// @brief 可变访问。
        [[nodiscard]] world::WorldModel& world() noexcept;

        /// @brief 只读访问（查询路径用）。
        [[nodiscard]] const world::WorldModel& world() const noexcept;

        [[nodiscard]] std::int32_t chunkX() const noexcept;

        [[nodiscard]] std::int32_t chunkZ() const noexcept;

        std::size_t evictIfDue(std::int32_t radius);

    private:
        CommandSession(
            std::unique_ptr<net::IConnection> connection, protocol::LoginOptions options
        );

        void wireWorld();

        std::unique_ptr<net::IConnection> connection_;
        protocol::LoginSession session_;
        world::WorldModel world_;

        bool joined_{false};

        std::chrono::steady_clock::time_point lastEvict_{};
    };

}  // namespace minelink::cli
