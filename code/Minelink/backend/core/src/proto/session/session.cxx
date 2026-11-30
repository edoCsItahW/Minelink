// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file session.cxx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/28 16:24
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
module protocol;

import std;

namespace minelink::protocol {

    namespace {

        inline constexpr std::size_t outbound_buffer_bytes = 64 * 1024;

        [[nodiscard]] std::size_t encodeChatMessage(
            std::string_view message, std::int64_t timestampMillis, std::span<std::byte> out
        ) noexcept {
            std::byte* current   = out.data();
            std::byte* const end = current + out.size();

            if (!wire_write(current, end, message)) return 0;

            // timestamp / salt 是**定长 8 字节 Long**，不是 VarLong。
            // 用 wire_write(int64) 会走 VarLong，1–10 字节，服务端字段整体错位。
            if (!writeLong(current, end, timestampMillis)) return 0;
            if (!writeLong(current, end, std::int64_t{0})) return 0;  // salt

            if (!wire_write(current, end, false)) return 0;            // has signature
            if (!wire_write(current, end, std::int32_t{0})) return 0;  // message count

            for (int i = 0; i < 3; ++i) {  // 20 bit 应答位图
                if (current == end) return 0;
                *current++ = std::byte{0};
            }

            return static_cast<std::size_t>(current - out.data());
        }

    }  // namespace

    class LoginSession::Sink final : public OutboundSink {
    public:
        Sink(
            net::IConnection& connection, FrameCodec& frame, std::vector<std::byte>& scratch
        ) noexcept
            : connection_(connection)
            , frame_(frame)
            , scratch_(scratch) {}

        [[nodiscard]] bool send(
            std::int32_t id, std::span<const std::byte> body
        ) override {
            const std::size_t size =
                frame_.encode(id, body, std::span<std::byte>{scratch_.data(), scratch_.size()});

            if (size == 0) return false;

            return connection_.writeAll(std::span<const std::byte>{scratch_.data(), size});
        }

    private:
        net::IConnection& connection_;
        FrameCodec& frame_;
        std::vector<std::byte>& scratch_;
    };

    LoginSession::LoginSession(net::IConnection& connection, LoginOptions options)
        : connection_(connection)
        , buffer_(options.readBufferBytes)
        , out_(outbound_buffer_bytes)
        , sink_(std::make_unique<Sink>(connection, frame_, out_)) {
        context_.options = std::move(options);
    }

    LoginSession::~LoginSession() {
        if (context_.current == SessionPhase::Play) closeGracefully(std::chrono::milliseconds{300});

        connection_.close();
    }

    void LoginSession::setPacketHandler(PacketHandler handler) {
        packetHandler_ = std::move(handler);
    }

    void LoginSession::setEventHandler(EventHandler handler) { eventHandler_ = std::move(handler); }

    bool LoginSession::start() {
        context_.now = std::chrono::steady_clock::now();

        const Transition transition = startSession(context_, *sink_);

        if (transition.failed != SessionFailure::None) return fail(transition.failed);

        if (transition.next) context_.current = *transition.next;

        return true;
    }

    bool LoginSession::pump() {
        context_.now = std::chrono::steady_clock::now();

        if (!drain()) return false;

        const std::span<std::byte> target = buffer_.writable();

        if (target.empty()) return fail(SessionFailure::BufferFull);

        const auto received = connection_.readSome(target);

        if (!received) {
            if (received.error() == NetError::Timeout) return true;

            return fail(
                received.error() == NetError::Closed ? SessionFailure::PeerClosed
                                                     : SessionFailure::ReadFailed
            );
        }

        if (*received == 0) return fail(SessionFailure::PeerClosed);

        buffer_.commit(*received);
        context_.now = std::chrono::steady_clock::now();

        return drain();
    }

    bool LoginSession::checkAlive(std::chrono::steady_clock::time_point now) {
        context_.now = now;

        if (!keepAliveExpired(context_, now)) return true;

        return fail(SessionFailure::KeepAliveTimeout);
    }

    bool LoginSession::say(std::string_view message) {
        if (context_.current != SessionPhase::Play) return false;

        std::array<std::byte, 512> body{};

        const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(
                                std::chrono::system_clock::now().time_since_epoch()
        )
                                .count();

        const std::size_t size = encodeChatMessage(message, millis, body);

        if (size == 0) return false;

        return sink_->send(
            v1_20_4::idOf(v1_20_4::play_c2s::chat_message),
            std::span<const std::byte>{body.data(), size}
        );
    }

    bool LoginSession::send(v1_20_4::play_c2s id, std::span<const std::byte> body) {
        // 只在 Play 阶段放行：在 Configuration/Login 阶段发 play 的包 ID，
        // 服务端会按当时的枚举表解释，轻则当成未知包、重则踢人。
        if (context_.current != SessionPhase::Play) return false;

        return sink_->send(v1_20_4::idOf(id), body);
    }

    bool LoginSession::drain() {
        for (;;) {
            std::size_t consumed = 0;

            const auto frame = frame_.decode(buffer_.data(), consumed);

            if (!frame) {
                if (frame.error() == FrameError::Truncated) return true;

                return fail(SessionFailure::FrameFailed);
            }

            const Transition transition = step(context_, frame->id, frame->payload, *sink_);

            if (!apply(transition, frame->id, frame->payload)) return false;

            buffer_.consume(consumed);
        }
    }

    bool LoginSession::apply(
        const Transition& transition, std::int32_t rawId, std::span<const std::byte> body
    ) {
        // 压缩阈值必须在下一次 send 之前生效（login 0x03 之后的所有帧都带压缩头）。
        if (transition.compression) frame_.enableCompression(*transition.compression);

        // --dumpPackets：在这里打印才看得到**全部**入站包（内部处理的 keep_alive/position
        // 不会进 packetHandler，只在 handler 里打印会漏掉它们）。
        if (context_.options.dumpPackets)
            std::println(
                "[recv] state={} id=0x{:02x} size={}", static_cast<int>(context_.current), rawId,
                body.size()
            );

        if (transition.forward) {
            if (packetHandler_) {
                packetHandler_(rawId, body);
                ++dispatched_;
            } else
                ++context_.ignored;
        }

        if (transition.raised != SessionEvent::None && eventHandler_)
            eventHandler_(transition.raised);

        if (transition.next) context_.current = *transition.next;

        if (transition.failed != SessionFailure::None) return fail(transition.failed);

        return true;
    }

    bool LoginSession::fail(SessionFailure why) {
        if (failure_ == SessionFailure::None) failure_ = why;

        context_.current = SessionPhase::Closed;

        connection_.close();

        return false;
    }

    SessionPhase LoginSession::phase() const noexcept { return context_.current; }

    const PlayerState& LoginSession::player() const noexcept { return context_.player; }

    SessionFailure LoginSession::failure() const noexcept { return failure_; }

    std::string_view LoginSession::dimensionType() const noexcept { return context_.dimensionType; }

    std::string_view LoginSession::disconnectReason() const noexcept {
        return context_.disconnectReason;
    }

    std::uint64_t LoginSession::ignoredPackets() const noexcept { return context_.ignored; }

    std::uint64_t LoginSession::dispatchedPackets() const noexcept { return dispatched_; }

    const std::array<std::uint64_t, 256>& LoginSession::packetCounts() const noexcept {
        return context_.packetCounts;
    }

    void LoginSession::closeGracefully(std::chrono::milliseconds budget) {
        if (context_.current == SessionPhase::Closed) return;

        connection_.shutdownSend();  // 先告诉对端"我不再发了"

        const auto deadline = std::chrono::steady_clock::now() + budget;
        std::array<std::byte, 8192> scratch{};

        while (std::chrono::steady_clock::now() < deadline) {
            const auto got = connection_.readSome(scratch);

            if (!got) {
                // 超时只是"这 20ms 没数据"，必须继续等；Closed/Io 才收工
                if (got.error() == NetError::Timeout) continue;
                break;
            }

            if (*got == 0) break;  // 对端 FIN
        }

        context_.current = SessionPhase::Closed;
    }

}  // namespace minelink::protocol