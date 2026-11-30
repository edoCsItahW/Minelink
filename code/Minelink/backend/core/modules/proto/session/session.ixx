// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file session.ixx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/28 16:20
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module protocol:session;

import std;
import net;
import :state;
import :frame;
import :frame_buffer;
import :packet_ids;

export namespace minelink::protocol {

    class LoginSession {
    public:
        using PacketHandler = std::function<void(std::int32_t id, std::span<const std::byte> body)>;

        using EventHandler = std::function<void(SessionEvent)>;

        LoginSession(net::IConnection& connection, LoginOptions options);

        ~LoginSession();

        LoginSession(const LoginSession&)            = delete;
        LoginSession& operator=(const LoginSession&) = delete;

        [[nodiscard]] bool start();

        [[nodiscard]] bool pump();

        [[nodiscard]] bool checkAlive(std::chrono::steady_clock::time_point now);

        [[nodiscard]] bool say(std::string_view message);

        [[nodiscard]] bool send(v1_20_4::play_c2s id, std::span<const std::byte> body);

        [[nodiscard]] SessionPhase phase() const noexcept;

        [[nodiscard]] const PlayerState& player() const noexcept;

        [[nodiscard]] SessionFailure failure() const noexcept;

        [[nodiscard]] std::string_view dimensionType() const noexcept;

        [[nodiscard]] std::string_view disconnectReason() const noexcept;

        [[nodiscard]] std::uint64_t ignoredPackets() const noexcept;

        [[nodiscard]] std::uint64_t dispatchedPackets() const noexcept;

        [[nodiscard]] const std::array<std::uint64_t, 256>& packetCounts() const noexcept;

        void setPacketHandler(PacketHandler handler);

        void setEventHandler(EventHandler handler);

    private:
        class Sink;

        [[nodiscard]] bool apply(
            const Transition& transition, std::int32_t rawId, std::span<const std::byte> body
        );

        [[nodiscard]] bool drain();

        [[nodiscard]] bool fail(SessionFailure why);

        void closeGracefully(std::chrono::milliseconds budget);

        net::IConnection& connection_;
        SessionContext context_;
        FrameBuffer buffer_;
        FrameCodec frame_;
        std::vector<std::byte> out_;
        std::unique_ptr<Sink> sink_;

        SessionFailure failure_{SessionFailure::None};
        std::uint64_t dispatched_{0};

        PacketHandler packetHandler_{};
        EventHandler eventHandler_{};
    };

}  // namespace minelink::protocol
