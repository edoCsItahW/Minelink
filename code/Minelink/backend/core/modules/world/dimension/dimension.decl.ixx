// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file dimension.decl.ixx 
 * @author edocsitahw 
 * @version 1.1
 * @date 2026/11/26 20:42
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module world:dimension.decl;

import std;

export namespace minelink::world {

    inline constexpr std::int32_t section_size = 16;

    inline constexpr std::size_t section_volume = static_cast<std::size_t>(section_size)
                                               * static_cast<std::size_t>(section_size)
                                               * static_cast<std::size_t>(section_size);

    inline constexpr std::int32_t max_sections_per_column = 32;

    struct Dimension {
        std::int32_t minY{-64};
        std::int32_t height{384};

        [[nodiscard]] constexpr std::int32_t sectionCount() const noexcept;

        [[nodiscard]] constexpr std::int32_t maxY() const noexcept;

        [[nodiscard]] constexpr bool contains(std::int32_t y) const noexcept;

        [[nodiscard]] constexpr std::int32_t toLocalY(std::int32_t y) const noexcept;
    };

    [[nodiscard]] constexpr Dimension dimensionFor(std::string_view dimensionType) noexcept;

}
