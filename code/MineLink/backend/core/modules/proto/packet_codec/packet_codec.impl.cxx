// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file packet_codec.impl.cxx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/28 16:13
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module protocol:packet_codec.impl;

import :packet_codec.decl;

export namespace minelink::protocol {

    template<typename P>
    [[nodiscard]] std::expected<P, WireError> decodePacket(Reader& reader) noexcept {
        P packet{};

        constexpr auto context = std::meta::access_context::unchecked();

        template for (constexpr auto member : std::define_static_array(
                          std::meta::nonstatic_data_members_of(^^P, context)
                      )) {
            using field_type = typename[:std::meta::type_of(member):];

            auto value = reader.read<field_type>();

            if (!value) return std::unexpected(value.error());

            packet.[:member:] = std::move(*value);
        }

        return packet;
    }

    template<typename P>
    [[nodiscard]] std::size_t encodePacket(const P& packet, std::span<std::byte> out) noexcept {
        std::byte* current   = out.data();
        std::byte* const end = current + out.size();

        constexpr auto context = std::meta::access_context::unchecked();

        template for (constexpr auto member : std::define_static_array(
                          std::meta::nonstatic_data_members_of(^^P, context)
                      )) {
            if (!wire_write(current, end, packet.[:member:])) return 0;
        }

        return static_cast<std::size_t>(current - out.data());
    }

}  // namespace minelink::protocol
