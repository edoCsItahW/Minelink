// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file dimension.impl.ixx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/26 20:45
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module world:dimension.impl;

import :dimension.decl;

export namespace minelink::world {

    // Dimension

    constexpr std::int32_t Dimension::sectionCount() const noexcept {
        return height / section_size;
    }

    constexpr std::int32_t Dimension::maxY() const noexcept { return minY + height; }

    constexpr bool Dimension::contains(std::int32_t y) const noexcept {
        return y >= minY && y < maxY();
    }

    constexpr std::int32_t Dimension::toLocalY(std::int32_t y) const noexcept { return y - minY; }

    // dimensionFor

    [[nodiscard]] constexpr Dimension dimensionFor(std::string_view dimensionType) noexcept {
        if (dimensionType == "minecraft:the_nether") return Dimension{0, 256};

        if (dimensionType == "minecraft:the_end") return Dimension{0, 256};

        return Dimension{-64, 384};
    }

}  // namespace minelink::world
