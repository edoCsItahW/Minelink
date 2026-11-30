// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file packet_def.ixx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/28 16:15
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module protocol:packet_def;

import std;

export namespace minelink::protocol {

    namespace v1_20_4 {

        namespace s2c {

            struct set_compression {
                std::int32_t threshold{};
            };

            struct update_health {
                float health{};
                std::int32_t food{};
                float saturation{};
            };

            struct synchronize_player_position {
                double x{};
                double y{};
                double z{};
                float yaw{};
                float pitch{};
                std::uint8_t flags{};
                std::int32_t teleport_id{};
            };

            struct chunk_batch_finished {
                std::int32_t batch_size{};
            };

            struct disconnect {
                std::string_view reason{};
            };

            struct kick_disconnect {};

            struct acknowledge_player_digging {
                std::int32_t sequence{};
            };

        }  // namespace s2c

        namespace c2s {

            struct teleport_confirm {
                std::int32_t teleport_id{};
            };

            struct position_look {
                double x{};
                double y{};
                double z{};
                float yaw{};
                float pitch{};
                bool on_ground{};
            };

            struct look {
                float yaw{};
                float pitch{};
                bool on_ground{};
            };

            struct flying {
                bool on_ground{};
            };

            struct block_dig {
                std::int32_t status{};
                std::uint64_t position{};
                std::uint8_t face{};
                std::int32_t sequence{};
            };

            struct held_item_slot {
                std::uint16_t slot{};
            };

            struct block_place {
                std::int32_t hand{};
                std::uint64_t position{};
                std::int32_t face{};
                float cursor_x{};
                float cursor_y{};
                float cursor_z{};
                bool inside_block{};
                std::int32_t sequence{};
            };

            struct client_information {
                std::string_view locale{};
                std::uint8_t view_distance{};
                std::int32_t chat_mode{};
                bool chat_colors{};
                std::uint8_t skin_parts{};
                std::int32_t main_hand{};
                bool text_filtering{};
                bool allow_listings{};
            };

            struct chunk_batch_received {
                float chunks_per_tick{};
            };

        }  // namespace c2s

    }  // namespace v1_20_4

}  // namespace minelink::protocol
