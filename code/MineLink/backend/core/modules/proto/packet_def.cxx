// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file packet_def.cxx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/28 16:15
 * @brief 扁平报文的声明：字段顺序即协议顺序。
 * @details **写声明前先看这张 wire 类型对照表**（坑都在这里）：
 *
 *          | C++ 类型 | 线上编码 | 典型字段 |
 *          |---|---|---|
 *          | `std::int32_t` | **VarInt** | 压缩阈值、teleport id、批量大小、food |
 *          | `std::uint8_t/16/32/64` | 定长大端 | entityId(定长 i32)、端口、flags |
 *          | `std::int64_t` | **VarLong** | 只用于 VarLong 字段 |
 *          | `float` / `double` | 定长大端 | 坐标、朝向、生命 |
 *          | `bool` | 1 字节 | — |
 *          | **定长 Long（8 字节 i64）** | **没有对应类型** → 必须手写 | Keep Alive |
 *
 *          定长 Long 之所以没有类型：`std::int64_t` 已被 VarLong 占用。这类包
 *          （目前只有 Keep Alive）在 `session/state.cpp` 里用 `readLong` / `writeLong` 手写。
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

            // 注意：Keep Alive 的 ID 是**定长 8 字节 Long**，而本工程的 wire 层把
            // `std::int64_t` 映射到 VarLong（见 `varlong.decl.cxx`），所以它**不能**声明在这里，
            // 否则会被编码成 1–10 字节。它的编解码在 `session/state.cpp` 里手写，用
            // `readLong` / `writeLong`。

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

            /// @brief login/config 的断开：reason 是 String。
            /// @note `std::string_view` 指向调用的 body 缓冲，只在本次 step 内有效。
            struct disconnect {
                std::string_view reason{};
            };

            /// @brief play 0x1B：reason 是 **anonymousNbt 文本组件**，不是 String。
            /// @details 用 `disconnect` 去解它会把 NBT 的类型字节当 VarInt 长度读，
            ///          断线原因变成空或乱码。这里先只声明"有这个包"，不解字段。
            /// TODO: 把 `world` 的 `skipNbtPayload` 上移到 `protocol:nbt` 后，解析其中的
            ///       `text` 字段（Compound → TAG_String "text"，或顶层 TAG_String）。
            struct kick_disconnect {};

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
                std::uint8_t flags{};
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
