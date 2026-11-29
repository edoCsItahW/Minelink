// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file state.ixx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/28 16:22
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module protocol:state;

import std;

export namespace minelink::protocol {

    enum class SessionPhase : std::uint8_t {
        Idle,
        LoggingIn,
        Configuring,
        Play,
        Closed,
    };

    enum class SessionFailure : std::uint8_t {
        None,
        AlreadyStarted,
        EncodeFailed,
        SendFailed,
        FrameFailed,
        BufferFull,
        PeerClosed,
        ReadFailed,
        PacketParse,
        KeepAliveParse,
        KeepAliveTimeout,
        JoinGameParse,
        DisconnectReceived
    };

    enum class SessionEvent : std::uint8_t {
        None,
        Joined,
        Disconnected,
    };

    struct PlayerState {
        std::int32_t entityId{-1};
        double x{};
        double y{};
        double z{};
        float yaw{};
        float pitch{};
        std::int32_t health{20};
        std::int32_t food{20};

        /// @brief 是否收到过 Synchronize Player Position。
        /// @note 未收到时 x/y/z 全是 0，任何"按玩家位置做事"的逻辑（如 chunk 淘汰）
        ///       必须先用它把这一阶段挡掉，否则会把出生点周围的 chunk 当成离原点太远删掉。
        bool hasPosition{false};
    };

    struct LoginOptions {
        std::string host;
        std::uint16_t port{25565};
        std::string username{"minelink"};
        std::int32_t protocol{765};
        std::uint8_t viewDistance{8};
        std::size_t readBufferBytes{4u * 1024u * 1024u};
        bool dumpPackets{false};
    };

    class OutboundSink {
    public:
        virtual ~OutboundSink() = default;

        [[nodiscard]] virtual bool send(
            std::int32_t id, std::span<const std::byte> body
        ) noexcept = 0;
    };

    struct Transition {
        std::optional<SessionPhase> next{};

        SessionFailure failed{SessionFailure::None};

        SessionEvent raised{SessionEvent::None};

        std::optional<std::int32_t> compression{};

        bool forward{false};
    };

    struct SessionContext {
        SessionPhase current{SessionPhase::Idle};
        PlayerState player{};

        std::string dimensionType;

        std::string disconnectReason;

        std::chrono::steady_clock::time_point now{};

        std::chrono::steady_clock::time_point lastKeepAlive{};

        LoginOptions options{};

        std::array<std::uint64_t, 256> packetCounts{};

        std::uint64_t ignored{0};
    };

    [[nodiscard]] Transition step(
        SessionContext& context, std::int32_t rawId, std::span<const std::byte> body,
        OutboundSink& out
    ) noexcept;

    [[nodiscard]] bool keepAliveExpired(
        const SessionContext& context, std::chrono::steady_clock::time_point now
    ) noexcept;

    [[nodiscard]] Transition startSession(SessionContext& context, OutboundSink& out) noexcept;

}  // namespace minelink::protocol
