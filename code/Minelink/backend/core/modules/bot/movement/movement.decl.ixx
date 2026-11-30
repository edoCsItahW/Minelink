// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file movement.decl.ixx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/29 15:19
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module bot:movement.decl;

import std;

export namespace minelink::bot {

    struct Vec3 {
        double x{};
        double y{};
        double z{};

        [[nodiscard]] friend constexpr bool operator==(const Vec3&, const Vec3&) noexcept = default;
    };

    struct Aabb {
        double minX{};
        double minY{};
        double minZ{};
        double maxX{};
        double maxY{};
        double maxZ{};

        [[nodiscard]] friend constexpr bool operator==(const Aabb&, const Aabb&) noexcept = default;
    };

    [[nodiscard]] float yawTo(double dx, double dz) noexcept;

    [[nodiscard]] float pitchTo(double dy, double horizontal) noexcept;

    [[nodiscard]] float wrapYaw(float yaw) noexcept;

    [[nodiscard]] float clampPitch(float pitch) noexcept;

    [[nodiscard]] constexpr Aabb playerAabb(const Vec3& feet) noexcept;

    [[nodiscard]] constexpr bool intersects(
        const Aabb& box, std::int32_t bx, std::int32_t by, std::int32_t bz
    ) noexcept;

    [[nodiscard]] constexpr std::uint64_t packBlockPos(
        std::int32_t x, std::int32_t y, std::int32_t z
    ) noexcept;

    [[nodiscard]] constexpr std::array<std::int32_t, 3> unpackBlockPos(std::uint64_t raw) noexcept;

}  // namespace minelink::bot
