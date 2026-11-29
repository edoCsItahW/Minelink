// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file cli_commands.ixx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/16 22:11
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module cli:cli_commands;

import std;
import :args;

export namespace minelink::cli {

    /// @brief 所有联网命令共用的**选项**（不是位置参数）。
    /// @details 位置参数留给各命令自己的载荷（`seconds` / `x y z` / `message`）。
    ///          如果把 host/port 也做成位置参数，`world get 0 64 0` 会被解析成
    ///          host="0"、port=64，命令永远不可能按文档写的形式用。
    struct CommonArgs {
        [[= help{"服务器地址（默认 127.0.0.1）"}]] std::string host = "127.0.0.1";
        [[= help{"端口（默认 25565）"}]] std::uint16_t port         = 25565;
        [[= help{"协议版本（默认 765）"}]] std::optional<std::int32_t> protocol = std::nullopt;
        [[= help{"用户名（默认 MineLinkBot）"}]] std::string username = "MineLinkBot";
        [[= short_name{'j'}, = help{"输出 JSON 摘要"}]] bool json      = false;
        [[= help{"打印收到的每个包（诊断）"}]] bool dumpPackets        = false;
    };

    /// @brief `async [秒数]`：登录、保持在线、维护世界模型。
    struct AsyncCmd : CommonArgs {
        [[= positional{0}, = help{"会话时长（秒）"}]] int seconds = 10;
        [[= help{"空闲超时（秒）"}]] int idleSeconds               = 90;
        [[= help{"服务器视距（用于 chunk 淘汰）"}]] int viewDistance = 8;
    };

    /// @brief `world get <x> <y> <z>`：查询某个世界坐标上的方块。
    struct WorldGetCmd : CommonArgs {
        [[= positional{0}, = help{"x"}]] int x = 0;
        [[= positional{1}, = help{"y"}]] int y = 64;
        [[= positional{2}, = help{"z"}]] int z = 0;
        [[= short_name{'w'}, = help{"等待 chunk 的最长秒数"}]] int waitSeconds = 15;
    };

    /// @brief `bot say <message>`：发送一条聊天消息。
    struct BotSayCmd : CommonArgs {
        [[= positional{0}, = help{"消息内容"}]] std::string message;
        [[= short_name{'n'}, = help{"重复次数"}]] int repeat        = 1;
        [[= short_name{'i'}, = help{"每次间隔（毫秒）"}]] int intervalMs = 1000;
    };

    using CommandVariant = std::variant<AsyncCmd, WorldGetCmd, BotSayCmd>;

    [[nodiscard]] int runCmd(const AsyncCmd& command);

    [[nodiscard]] int runCmd(const WorldGetCmd& command);

    [[nodiscard]] int runCmd(const BotSayCmd& command);

}  // namespace minelink::cli
