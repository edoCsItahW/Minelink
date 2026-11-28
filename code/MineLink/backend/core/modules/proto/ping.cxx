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
 * @date 2026/11/28 15:59
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module protocol:ping;

import std;
import net;

export namespace minelink::protocol {

    struct PingResult {
        std::int32_t protocol{};
        std::string version;
        std::string json;
    };

    enum class PingError : std::uint8_t {
        Transport,
        MalformedResponse,
    };

    [[nodiscard]] std::vector<std::byte> buildStatusHandshakeBody(
        const net::Endpoint& endpoint, std::int32_t protocolVersion
    );

    [[nodiscard]] std::optional<PingResult> parseStatusJson(std::string_view json) noexcept;

    [[nodiscard]] std::expected<PingResult, PingError> ping(
        const net::Endpoint& endpoint, std::chrono::milliseconds timeout
    ) noexcept;

}  // namespace minelink::protocol
