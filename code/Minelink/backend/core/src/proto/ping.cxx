// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file ping.cxx 
 * @author edocsitahw 
 * @version 1.1
 * @date 2026/11/28 16:09
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
module protocol;

import std;
import utils;

namespace minelink::protocol {

    namespace {

        inline constexpr std::size_t status_read_bytes = 64 * 1024;

        template<typename... Ts>
        [[nodiscard]] std::size_t writeBody(
            std::span<std::byte> out, const Ts&... values
        ) noexcept {
            std::byte* current   = out.data();
            std::byte* const end = current + out.size();

            if (!(wire_write(current, end, values) && ...)) return 0;

            return static_cast<std::size_t>(current - out.data());
        }

        /// @brief 在 JSON 对象里按名字取子值；不是对象或没有该键时返回 nullptr。
        /// @note 用 `Json::Object` 的透明比较（`std::less<>`）做零分配查找。
        [[nodiscard]] const Json* member(const Json& object, std::string_view key) noexcept {
            if (!object.isObject()) return nullptr;

            const auto& members = object.asObject();
            const auto  found   = members.find(key);

            return found == members.end() ? nullptr : &found->second;
        }

    }  // namespace

    std::vector<std::byte> buildStatusHandshakeBody(
        const net::Endpoint& endpoint, std::int32_t protocolVersion
    ) {
        std::array<std::byte, 512> buffer{};

        const std::size_t size = writeBody(
            buffer, protocolVersion, std::string_view{endpoint.host}, endpoint.port,
            std::int32_t{1}  // nextState = status
        );

        if (size == 0) return {};

        return std::vector<std::byte>{buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(size)};
    }

    std::optional<PingResult> parseStatusJson(std::string_view json) noexcept {
        // 分两步：先语法（parseJson，不抛），再按需取字段。
        // 这里**故意不用** fromJson<StatusPayload>：
        //   1) 只取两个字段，为它引入"结构体反射解码"是过度抽象（N=1 不满足"抽象有证据"）；
        //   2) 现有结构体解码路径在当前工具链上不可用——`struct_meta_v` 持有 std::vector，
        //      consteval 里的分配不能进入常量表达式（GCC 16 报 "refers to a result of
        //      'operator new'"）。若将来要修，做法与 `cli/args` 相同：把表换成
        //      `std::array<FieldEntry<T>, N>`，N 由 consteval 计数给出。
        const auto document = parseJson(json);

        if (!document) return std::nullopt;

        const Json* version = member(*document, "version");

        if (version == nullptr) return std::nullopt;

        PingResult result{.json = std::string{json}};

        if (const Json* name = member(*version, "name"); name != nullptr && name->isString())
            result.version = name->asString();

        if (const Json* protocol = member(*version, "protocol");
            protocol != nullptr && protocol->isInt())
            result.protocol = static_cast<std::int32_t>(protocol->asInt());

        return result;
    }

    std::expected<PingResult, PingError> ping(
        const net::Endpoint& endpoint, std::chrono::milliseconds timeout
    ) noexcept {
        auto connection = net::connectTcp(endpoint, timeout, timeout);

        if (!connection) return std::unexpected(PingError::Transport);

        FrameCodec frame;  // status 阶段没有压缩

        std::array<std::byte, 1024> out{};

        const auto handshakeBody = buildStatusHandshakeBody(endpoint, v1_20_4::protocol_version);

        std::size_t size = frame.encode(
            v1_20_4::idOf(v1_20_4::handshake_c2s::set_protocol), handshakeBody, out
        );

        if (size == 0 || !(*connection)->writeAll(std::span<const std::byte>{out.data(), size}))
            return std::unexpected(PingError::Transport);

        size = frame.encode(v1_20_4::idOf(v1_20_4::status_c2s::ping_start), {}, out);

        if (size == 0 || !(*connection)->writeAll(std::span<const std::byte>{out.data(), size}))
            return std::unexpected(PingError::Transport);

        std::vector<std::byte> in(status_read_bytes);
        std::size_t            length = 0;

        for (;;) {
            std::size_t consumed = 0;

            const auto decoded = frame.decode(std::span<const std::byte>{in.data(), length}, consumed);

            if (decoded) {
                Reader reader{decoded->payload};

                const auto json = reader.read<std::string_view>();

                if (!json) return std::unexpected(PingError::MalformedResponse);

                auto result = parseStatusJson(*json);

                if (!result) return std::unexpected(PingError::MalformedResponse);

                return *result;
            }

            if (decoded.error() != FrameError::Truncated || length == in.size())
                return std::unexpected(PingError::MalformedResponse);

            const auto got = (*connection)->readSome(
                std::span{in.data() + length, in.size() - length}
            );

            if (!got) return std::unexpected(PingError::Transport);

            if (*got == 0) return std::unexpected(PingError::Transport);

            length += *got;
        }
    }

}  // namespace minelink::protocol