// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file cli_session.decl.ixx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/30 12:34
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module cli:cli_session.decl;

import std;
import bot;
import world;
import protocol;
import :cli_commands;

export namespace minelink::cli {

    class CommandSession {
    public:
        [[nodiscard]] static std::unique_ptr<CommandSession> open(
            const CommonArgs& args, std::chrono::milliseconds ioTimeout,
            std::uint8_t viewDistance = 8
        );

        ~CommandSession();

        CommandSession(const CommandSession&)            = delete;
        CommandSession& operator=(const CommandSession&) = delete;

        [[nodiscard]] bool start();

        [[nodiscard]] bool pump();

        template<typename Self>
        [[nodiscard]] auto& world(this Self& self) noexcept;

        [[nodiscard]] bool waitFor(protocol::SessionPhase target, std::chrono::seconds limit);

        [[nodiscard]] bool waitForJoined(std::chrono::seconds limit);

        template<typename Self>
        [[nodiscard]] auto& session(this Self& self) noexcept;

        template<typename Self>
        [[nodiscard]] auto& bot(this Self& self) noexcept;

    private:
        explicit CommandSession(std::unique_ptr<bot::Bot> bot);

        std::unique_ptr<bot::Bot> bot_;
    };

}  // namespace minelink::cli
