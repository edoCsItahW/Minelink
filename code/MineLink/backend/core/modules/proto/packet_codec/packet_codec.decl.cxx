// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file packet_codec.decl.cxx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/28 16:12
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module protocol:packet_codec.decl;

import std;
import base;
import :reader;

export namespace minelink::protocol {

    inline constexpr std::size_t packet_buffer_bytes = 512;

    template<typename P>
    [[nodiscard]] std::expected<P, WireError> decodePacket(Reader& reader) noexcept;

    template<typename P>
    [[nodiscard]] std::size_t encodePacket(const P& packet, std::span<std::byte> out) noexcept;

}  // namespace minelink::protocol
