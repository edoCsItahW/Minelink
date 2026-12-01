// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file state.cxx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/28 16:27
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
module protocol;

import std;
import :state;

namespace minelink::protocol {

    namespace {

        using namespace v1_20_4;

        inline constexpr std::chrono::seconds keep_alive_timeout{30};

        inline constexpr float chunks_per_tick = 16.0f;

        [[nodiscard]] Transition fail(SessionFailure why) noexcept {
            return {
                .next   = SessionPhase::Closed,
                .failed = why,
                .raised = SessionEvent::Disconnected,
            };
        }

        [[nodiscard]] Transition unchanged() noexcept { return {}; }

        template<typename P>
        [[nodiscard]] bool sendFlat(OutboundSink& out, std::int32_t id, const P& packet) noexcept {
            std::array<std::byte, packet_buffer_bytes> buffer{};

            const std::size_t size = encodePacket(packet, buffer);

            if (size == 0) return false;

            return out.send(id, std::span<const std::byte>{buffer.data(), size});
        }

        [[nodiscard]] bool sendEmpty(OutboundSink& out, std::int32_t id) noexcept {
            return out.send(id, {});
        }

        template<typename... Ts>
        [[nodiscard]] std::size_t writeBody(
            std::span<std::byte> out, const Ts&... values
        ) noexcept {
            std::byte* current   = out.data();
            std::byte* const end = current + out.size();

            if (!(wire_write(current, end, values) && ...)) return 0;

            return static_cast<std::size_t>(current - out.data());
        }

        // 步骤函数

        [[nodiscard]] bool sendClientInformation(
            const SessionContext& context, OutboundSink& out
        ) noexcept {
            return sendFlat(
                out, idOf(config_c2s::settings),
                c2s::client_information{
                    .locale         = "zh_cn",
                    .view_distance  = context.options.viewDistance,
                    .chat_mode      = 0,
                    .chat_colors    = true,
                    .skin_parts     = 0x7F,
                    .main_hand      = 1,
                    .text_filtering = false,
                    .allow_listings = true,
                }
            );
        }

        [[nodiscard]] Transition handlePosition(
            SessionContext& context, std::span<const std::byte> body, OutboundSink& out
        ) noexcept {
            Reader reader{body};

            const auto packet = decodePacket<s2c::synchronize_player_position>(reader);
            if (!packet) return fail(SessionFailure::PacketParse);

            // 声明与协议不符时立刻失败：否则"少读一个字段"会安静地活到服务端踢人为止。
            if (reader.remaining() != 0) return fail(SessionFailure::PacketParse);

            // flags 是"相对量"位图：置位表示该字段叠加在**当前值**上（插件/特殊传送会用）。
            // 忽略它会在相对传送时把玩家位置写成一个绝对值，位置直接飞掉。
            const std::uint8_t flags = packet->flags;

            context.player.x = (flags & 0x01) != 0 ? context.player.x + packet->x : packet->x;
            context.player.y = (flags & 0x02) != 0 ? context.player.y + packet->y : packet->y;
            context.player.z = (flags & 0x04) != 0 ? context.player.z + packet->z : packet->z;

            context.player.yaw =
                (flags & 0x08) != 0 ? context.player.yaw + packet->yaw : packet->yaw;
            context.player.pitch =
                (flags & 0x10) != 0 ? context.player.pitch + packet->pitch : packet->pitch;

            context.player.hasPosition = true;

            if (!sendFlat(
                    out, idOf(play_c2s::teleport_confirm),
                    c2s::teleport_confirm{.teleport_id = packet->teleport_id}
                ))
                return fail(SessionFailure::SendFailed);

            // 回执必须是**解析后的绝对位置**，不能直接回包里的相对增量。
            if (!sendFlat(
                    out, idOf(play_c2s::position_look),
                    c2s::position_look{
                        .x         = context.player.x,
                        .y         = context.player.y,
                        .z         = context.player.z,
                        .yaw       = context.player.yaw,
                        .pitch     = context.player.pitch,
                        .on_ground = 0x01,  // on ground
                    }
                ))
                return fail(SessionFailure::SendFailed);

            return unchanged();
        }

        /// @brief Keep Alive：ID 是**定长 8 字节 Long**，必须原样回显。
        /// @note 这里不能用 `decodePacket` / `encodePacket`：本工程的 wire 层把
        ///       `std::int64_t` 映射成 VarLong（`varlong.decl.cxx:28-39`），套用会把 8 字节
        ///       编码成 1–10 字节；服务端用 `readLong` 解析，读到长度不符就抛
        ///       `IndexOutOfBoundsException` 并断连（实测：登录约 25 秒后掉线）。
        [[nodiscard]] Transition handleKeepAlive(
            SessionContext& context, std::span<const std::byte> body, OutboundSink& out
        ) noexcept {
            if (body.size() != sizeof(std::int64_t)) return fail(SessionFailure::KeepAliveParse);

            const std::byte* current   = body.data();
            const std::byte* const end = body.data() + body.size();

            const auto keepAlive = readLong(current, end);
            if (!keepAlive) return fail(SessionFailure::KeepAliveParse);

            context.lastKeepAlive = context.now;

            std::array<std::byte, sizeof(std::int64_t)> payload{};

            std::byte* cursor = payload.data();

            if (!writeLong(cursor, payload.data() + payload.size(), *keepAlive))
                return fail(SessionFailure::SendFailed);

            const std::int32_t wireId = context.current == SessionPhase::Play
                                          ? idOf(play_c2s::keep_alive)
                                          : idOf(config_c2s::keep_alive);

            if (!out.send(wireId, std::span<const std::byte>{payload.data(), payload.size()}))
                return fail(SessionFailure::SendFailed);

            return unchanged();
        }

        [[nodiscard]] Transition handleHealth(
            SessionContext& context, std::span<const std::byte> body
        ) noexcept {
            Reader reader{body};

            const auto packet = decodePacket<s2c::update_health>(reader);
            if (!packet) return fail(SessionFailure::PacketParse);
            if (reader.remaining() != 0) return fail(SessionFailure::PacketParse);

            context.player.health = static_cast<std::int32_t>(packet->health);
            context.player.food   = packet->food;

            return unchanged();
        }

        [[nodiscard]] Transition handleChunkBatch(
            std::span<const std::byte> body, OutboundSink& out
        ) noexcept {
            Reader reader{body};

            const auto packet = decodePacket<s2c::chunk_batch_finished>(reader);
            if (!packet) return fail(SessionFailure::PacketParse);
            if (reader.remaining() != 0) return fail(SessionFailure::PacketParse);

            if (!sendFlat(
                    out, idOf(play_c2s::chunk_batch_received),
                    c2s::chunk_batch_received{.chunks_per_tick = chunks_per_tick}
                ))
                return fail(SessionFailure::SendFailed);

            return unchanged();
        }

        [[nodiscard]] Transition handleDisconnect(
            SessionContext& context, std::span<const std::byte> body
        ) noexcept {
            Reader reader{body};

            if (const auto packet = decodePacket<s2c::disconnect>(reader))
                context.disconnectReason.assign(packet->reason);

            // 不清 dimensionType：会话虽已结束，但事后诊断（摘要/日志）需要知道断在哪个维度。

            return {
                .next   = SessionPhase::Closed,
                .failed = SessionFailure::DisconnectReceived,
                .raised = SessionEvent::Disconnected,
            };
        }

        /// @brief play 0x1B：reason 是 anonymousNbt 文本组件，**不能**按 String 解。
        /// @note 用 `decodePacket<s2c::disconnect>` 会把 NBT 的类型字节当 VarInt 长度，
        ///       原因变成空串或乱码。这里先只记录"是 NBT"，不解内容。
        /// TODO: `protocol:nbt` 分区建立后，从这里取 Compound 的 `text` 字段。
        [[nodiscard]] Transition handlePlayKick(SessionContext& context) noexcept {
            context.disconnectReason.assign("<nbt 文本组件>");

            return {
                .next   = SessionPhase::Closed,
                .failed = SessionFailure::DisconnectReceived,
                .raised = SessionEvent::Disconnected,
            };
        }

        [[nodiscard]] Transition handleJoinGame(
            SessionContext& context, std::span<const std::byte> body
        ) noexcept {
            Reader reader{body};

            const auto entityId   = reader.read<std::uint32_t>();  // 定长 i32，不是 VarInt
            const auto hardcore   = reader.read<bool>();
            const auto worldCount = reader.read<std::int32_t>();  // VarInt

            if (!entityId || !hardcore || !worldCount || *worldCount < 0 || *worldCount > 64)
                return fail(SessionFailure::JoinGameParse);

            for (std::int32_t i = 0; i < *worldCount; ++i)
                if (!reader.read<std::string_view>()) return fail(SessionFailure::JoinGameParse);

            for (int i = 0; i < 3; ++i)  // maxPlayers / viewDistance / simulationDistance
                if (!reader.read<std::int32_t>()) return fail(SessionFailure::JoinGameParse);

            for (int i = 0; i < 3;
                 ++i)  // reducedDebugInfo / enableRespawnScreen / doLimitedCrafting
                if (!reader.read<bool>()) return fail(SessionFailure::JoinGameParse);

            const auto dimensionType = reader.read<std::string_view>();
            if (!dimensionType) return fail(SessionFailure::JoinGameParse);

            context.player.entityId = std::bit_cast<std::int32_t>(*entityId);
            context.dimensionType.assign(*dimensionType);

            return {.raised = SessionEvent::Joined};
        }

        // 分派表

        [[nodiscard]] Transition stepLogin(
            SessionContext& context, login_s2c id, std::span<const std::byte> body,
            OutboundSink& out
        ) noexcept {
            switch (id) {
                case login_s2c::compress: {
                    Reader reader{body};

                    const auto packet = decodePacket<s2c::set_compression>(reader);
                    if (!packet) return fail(SessionFailure::PacketParse);

                    return {.compression = packet->threshold};
                }

                case login_s2c::success:
                    // 顺序：acknowledged → settings → 进入 Configuring
                    if (!sendEmpty(out, idOf(login_c2s::login_acknowledged)))
                        return fail(SessionFailure::SendFailed);

                    if (!sendClientInformation(context, out))
                        return fail(SessionFailure::SendFailed);

                    return {.next = SessionPhase::Configuring};

                case login_s2c::disconnect: return handleDisconnect(context, body);
            }

            return {.forward = true};
        }

        [[nodiscard]] Transition stepConfig(
            SessionContext& context, config_s2c id, std::span<const std::byte> body,
            OutboundSink& out
        ) noexcept {
            switch (id) {
                case config_s2c::keep_alive: return handleKeepAlive(context, body, out);

                case config_s2c::finish_configuration:
                    if (!sendEmpty(out, idOf(config_c2s::finish_configuration)))
                        return fail(SessionFailure::SendFailed);

                    context.lastKeepAlive = context.now;

                    return {.next = SessionPhase::Play};

                case config_s2c::disconnect: return handleDisconnect(context, body);

                case config_s2c::registry_data: return {.forward = true};
            }

            return {.forward = true};
        }

        [[nodiscard]] Transition stepPlay(
            SessionContext& context, play_s2c id, std::span<const std::byte> body, OutboundSink& out
        ) noexcept {
            switch (id) {
                case play_s2c::synchronize_player_position:
                    return handlePosition(context, body, out);

                case play_s2c::keep_alive: return handleKeepAlive(context, body, out);

                case play_s2c::update_health: return handleHealth(context, body);

                case play_s2c::login: return handleJoinGame(context, body);

                case play_s2c::kick_disconnect: return handlePlayKick(context);

                case play_s2c::chunk_batch_finished: return handleChunkBatch(body, out);

                case play_s2c::chunk_batch_start:
                    return unchanged();  // 空包，无需回执

                // 世界相关的包：protocol 不认识 world，交给上层 handler。
                case play_s2c::map_chunk:
                case play_s2c::block_change:
                case play_s2c::multi_block_change:
                case play_s2c::update_light: return {.forward = true};
            }

            return {.forward = true};
        }

    }  // namespace

    Transition step(
        SessionContext& context, std::int32_t rawId, std::span<const std::byte> body,
        OutboundSink& out
    ) noexcept {
        if (rawId >= 0 && rawId < 256) ++context.packetCounts[static_cast<std::size_t>(rawId)];

        switch (context.current) {
            case SessionPhase::Idle:
            case SessionPhase::Closed: return unchanged();

            case SessionPhase::LoggingIn: {
                const auto id = asId<login_s2c>(rawId);
                return id ? stepLogin(context, *id, body, out) : Transition{.forward = true};
            }

            case SessionPhase::Configuring: {
                const auto id = asId<config_s2c>(rawId);
                return id ? stepConfig(context, *id, body, out) : Transition{.forward = true};
            }

            case SessionPhase::Play: {
                const auto id = asId<play_s2c>(rawId);
                return id ? stepPlay(context, *id, body, out) : Transition{.forward = true};
            }
        }

        return unchanged();
    }

    bool keepAliveExpired(
        const SessionContext& context, std::chrono::steady_clock::time_point now
    ) noexcept {
        if (context.current != SessionPhase::Play) return false;

        return now - context.lastKeepAlive > keep_alive_timeout;
    }

    Transition startSession(SessionContext& context, OutboundSink& out) noexcept {
        if (context.current != SessionPhase::Idle) return fail(SessionFailure::AlreadyStarted);

        // Handshake：协议版本(VarInt) + 地址(String) + 端口(u16 定长) + nextState=2 登录
        std::array<std::byte, 512> handshake{};

        const std::size_t handshakeSize = writeBody(
            handshake, context.options.protocol, std::string_view{context.options.host},
            context.options.port, std::int32_t{2}
        );

        if (handshakeSize == 0) return fail(SessionFailure::EncodeFailed);

        if (!out.send(
                idOf(handshake_c2s::set_protocol),
                std::span<const std::byte>{handshake.data(), handshakeSize}
            ))
            return fail(SessionFailure::SendFailed);

        // Login Start：用户名(String) + UUID(16 字节，全零表示"由服务端分配"）
        std::array<std::byte, 128> loginStart{};

        std::byte* current   = loginStart.data();
        std::byte* const end = current + loginStart.size();

        if (!wire_write(current, end, std::string_view{context.options.username}))
            return fail(SessionFailure::EncodeFailed);

        if (static_cast<std::size_t>(end - current) < 16) return fail(SessionFailure::EncodeFailed);

        for (int i = 0; i < 16; ++i) *current++ = std::byte{0};

        if (!out.send(
                idOf(login_c2s::login_start),
                std::span<const std::byte>{
                    loginStart.data(), static_cast<std::size_t>(current - loginStart.data())
                }
            ))
            return fail(SessionFailure::SendFailed);

        return {.next = SessionPhase::LoggingIn};
    }

}  // namespace minelink::protocol
