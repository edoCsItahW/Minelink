// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file movement.impl.ixx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/29 15:28
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module bot:movement.impl;

import :movement.decl;

export namespace minelink::bot {

    inline constexpr double player_half_width = 0.3;

    inline constexpr double player_height = 1.8;

    inline constexpr double eye_height = 1.62;

    constexpr Aabb playerAabb(const Vec3& feet) noexcept {
        return Aabb{
            feet.x - player_half_width, feet.y,
            feet.z - player_half_width, feet.x + player_half_width,
            feet.y + player_height,     feet.z + player_half_width,
        };
    }

    constexpr bool intersects(
        const Aabb& box, std::int32_t bx, std::int32_t by, std::int32_t bz
    ) noexcept {
        return box.minX < static_cast<double>(bx) + 1.0 && box.maxX > static_cast<double>(bx)
            && box.minY < static_cast<double>(by) + 1.0 && box.maxY > static_cast<double>(by)
            && box.minZ < static_cast<double>(bz) + 1.0 && box.maxZ > static_cast<double>(bz);
    }

    constexpr std::uint64_t packBlockPos(std::int32_t x, std::int32_t y, std::int32_t z) noexcept {
        return (static_cast<std::uint64_t>(x & 0x3FFFFFF) << 38)
             | (static_cast<std::uint64_t>(z & 0x3FFFFFF) << 12)
             | static_cast<std::uint64_t>(y & 0xFFF);
    }

    constexpr std::array<std::int32_t, 3> unpackBlockPos(std::uint64_t raw) noexcept {
        const auto signedRaw = std::bit_cast<std::int64_t>(raw);

        return {
            static_cast<std::int32_t>(signedRaw >> 38),
            static_cast<std::int32_t>(std::bit_cast<std::int64_t>(raw << 52) >> 52),
            static_cast<std::int32_t>(std::bit_cast<std::int64_t>(raw << 26) >> 38),
        };
    }

}  // namespace minelink::bot
