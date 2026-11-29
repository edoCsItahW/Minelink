// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file world.cpp
 * @author edocsitahw
 * @version 2.0
 * @date 2026/11/26
 * @brief `world get <x> <y> <z>`：等目标 chunk 到达，然后查方块 / 光照 / heightmap。
 * @details 这是交接文档里的 A3 项（之前没有查询命令）。实现上不新开连接逻辑，
 *          复用 `cli:session` 的脚手架；查询本身是一次 O(1) 的位运算。
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
module cli;

import std;
import world;
import utils;
import :args;
import protocol;
import :cli_session;
import :cli_commands;

namespace minelink::cli {

    namespace {

        /// @brief 世界坐标 → chunk 坐标（向下取整）。
        [[nodiscard]] std::int32_t toChunk(std::int32_t block) noexcept {
            return block >= 0 ? block / world::section_size
                              : (block - (world::section_size - 1)) / world::section_size;
        }

        /// @brief 一直推进到目标 chunk 到齐或超时。
        [[nodiscard]] bool waitForChunk(
            CommandSession& session, std::int32_t chunkX, std::int32_t chunkZ,
            std::chrono::seconds limit
        ) {
            const auto deadline = std::chrono::steady_clock::now() + limit;

            while (std::chrono::steady_clock::now() < deadline) {
                if (session.world().hasChunk(chunkX, chunkZ)) return true;

                if (!session.pump()) return false;

                if (!session.session().checkAlive(std::chrono::steady_clock::now())) return false;
            }

            return session.world().hasChunk(chunkX, chunkZ);
        }

    }  // namespace

    int runCmd(const WorldGetCmd& command) {
        auto session = CommandSession::open(command, std::chrono::milliseconds(20));

        if (!session) {
            std::println(std::cerr, "连接失败: {}:{}", command.host, command.port);

            return 1;
        }

        if (!session->start()
            || !session->waitFor(protocol::SessionPhase::Play, std::chrono::seconds(15))) {
            std::println(std::cerr, "未能进入 Play: {}", enumName(session->session().failure()));

            return 1;
        }

        const auto chunkX = toChunk(command.x);
        const auto chunkZ = toChunk(command.z);

        if (!waitForChunk(*session, chunkX, chunkZ, std::chrono::seconds(command.waitSeconds))) {
            std::println(
                std::cerr, "chunk ({}, {}) 未在 {}s 内到达（已加载 {} 个）", chunkX, chunkZ,
                command.waitSeconds, session->world().chunkCount()
            );

            return 1;
        }

        auto& world = session->world();

        const std::uint32_t state = world.blockState(command.x, command.y, command.z);

        const std::string_view name = world.blockName(command.x, command.y, command.z);

        const std::int32_t surface =
            world.heightmap(world::HeightmapKind::WorldSurface, command.x, command.z);

        if (command.json) {
            // 摘要结构体字段名即键名，无需注解。
            struct BlockReport {
                std::int32_t x;
                std::int32_t y;
                std::int32_t z;
                std::string name;
                std::uint32_t state;
                std::uint8_t skyLight;
                std::uint8_t blockLight;
                std::int32_t surfaceY;
            };

            std::println(
                "{}", toJson(
                          BlockReport{
                              .x          = command.x,
                              .y          = command.y,
                              .z          = command.z,
                              .name       = std::string{name},
                              .state      = state,
                              .skyLight   = world.skyLight(command.x, command.y, command.z),
                              .blockLight = world.blockLight(command.x, command.y, command.z),
                              .surfaceY   = surface,
                          }
                      )
                          .toString(2)
            );

            return 0;
        }

        std::println("({}, {}, {}) = {} (state={})", command.x, command.y, command.z, name, state);
        std::println(
            "skyLight={} blockLight={} surfaceY={}",
            world.skyLight(command.x, command.y, command.z),
            world.blockLight(command.x, command.y, command.z), surface
        );

        return 0;
    }

}  // namespace minelink::cli
