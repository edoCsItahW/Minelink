// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file packet_ids.decl.cxx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/18 13:38
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module protocol:packet_ids.decl;

import std;

export namespace minelink::protocol {

    namespace v1_20_4 {

        inline constexpr std::int32_t protocol_version = 765;

        enum class handshake_c2s : std::int32_t {
            set_protocol = 0x00,
        };

        enum class status_c2s : std::int32_t {
            ping_start = 0x00,
        };

        enum class status_s2c : std::int32_t {
            server_info = 0x00,
        };

        enum class login_c2s : std::int32_t {
            login_start        = 0x00,
            login_acknowledged = 0x03,
        };

        enum class login_s2c : std::int32_t {
            disconnect = 0x00,
            success    = 0x02,
            compress   = 0x03,
        };

        enum class config_c2s : std::int32_t {
            settings             = 0x00,
            finish_configuration = 0x02,
            keep_alive           = 0x03,
        };

        enum class config_s2c : std::int32_t {
            disconnect           = 0x01,
            finish_configuration = 0x02,
            keep_alive           = 0x03,
            registry_data        = 0x05,
        };

        enum class play_c2s : std::int32_t {
            teleport_confirm     = 0x00,
            chat_message         = 0x05,
            chunk_batch_received = 0x07,
            keep_alive           = 0x15,
            position             = 0x17,
            position_look        = 0x18,
        };

        enum class play_s2c : std::int32_t {
            block_change                = 0x09,
            chunk_batch_finished        = 0x0C,
            chunk_batch_start           = 0x0D,
            kick_disconnect             = 0x1B,
            keep_alive                  = 0x24,
            map_chunk                   = 0x25,
            update_light                = 0x28,
            login                       = 0x29,
            synchronize_player_position = 0x3E,
            multi_block_change          = 0x47,
            update_health               = 0x5B,
        };

        template<typename E>
        [[nodiscard]] consteval bool valuesUnique();

        /// @brief 把原始整数 ID 归一化成强类型；不在该 ID 空间内返回 nullopt。
        /// @note 不做 `static_cast<E>`：越界值是 UB，而服务端可以发任何字节。
        template<typename E>
        [[nodiscard]] constexpr std::optional<E> asId(std::int32_t raw) noexcept;

        /// @brief 把强类型 ID 转成线上整数：只在"发出去 / 写日志"这两处需要。
        template<typename E>
        [[nodiscard]] constexpr std::int32_t idOf(E value) noexcept;

        /// @brief 该 ID 空间里声明的包数；诊断/覆盖率用。
        template<typename E>
        [[nodiscard]] consteval std::size_t idCount();

    }  // namespace v1_20_4

}  // namespace minelink::protocol
