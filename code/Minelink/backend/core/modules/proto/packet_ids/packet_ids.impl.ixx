// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file packet_ids.impl.ixx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/28 17:45
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module protocol:packet_ids.impl;

import std;

export namespace minelink::protocol {

    namespace v1_20_4 {

        namespace detail {

            template<typename E>
            inline constexpr auto id_space_v = []() consteval {
                constexpr auto enumerators =
                    std::define_static_array(std::meta::enumerators_of(^^E));

                std::array<E, enumerators.size()> values{};

                for (std::size_t i = 0; i < enumerators.size(); ++i)
                    values[i] = std::meta::extract<E>(enumerators[i]);

                std::ranges::sort(values, {}, [](E v) { return static_cast<std::int32_t>(v); });

                return values;
            }();

            template<typename E>
            [[nodiscard]] constexpr std::int32_t raw(E value) noexcept {
                return static_cast<std::int32_t>(value);
            }

        }  // namespace detail

        template<typename E>
        [[nodiscard]] consteval bool valuesUnique() {
            const auto& values = detail::id_space_v<E>;

            for (std::size_t i = 1; i < values.size(); ++i)
                if (detail::raw(values[i - 1]) == detail::raw(values[i])) return false;

            return true;
        }

        template<typename E>
        [[nodiscard]] constexpr std::optional<E> asId(std::int32_t raw) noexcept {
            const auto& values = detail::id_space_v<E>;

            const auto it = std::ranges::lower_bound(values, raw, {}, [](E v) {
                return static_cast<std::int32_t>(v);
            });

            if (it == values.end() || static_cast<std::int32_t>(*it) != raw) return std::nullopt;

            return *it;
        }

        template<typename E>
        [[nodiscard]] constexpr std::int32_t idOf(E value) noexcept {
            return static_cast<std::int32_t>(value);
        }

        template<typename E>
        [[nodiscard]] consteval std::size_t idCount() {
            return detail::id_space_v<E>.size();
        }

    }  // namespace v1_20_4

}  // namespace minelink::protocol
