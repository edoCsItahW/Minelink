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

    struct CommonArgs {
        [[= help{"服务器地址（默认 127.0.0.1）"}]] std::string host             = "127.0.0.1";
        [[= help{"端口（默认 25565）"}]] std::uint16_t port                     = 25565;
        [[= help{"协议版本（默认 765）"}]] std::optional<std::int32_t> protocol = std::nullopt;
        [[= help{"用户名（默认 MineLinkBot）"}]] std::string username           = "MineLinkBot";
        [[= short_name{'j'}, = help{"输出 JSON 摘要"}]] bool json               = false;
        [[= help{"打印收到的每个包（诊断）"}]] bool dumpPackets                 = false;
    };

    struct AsyncCmd : CommonArgs {
        [[= positional{0}, = help{"会话时长（秒）"}]] int seconds    = 10;
        [[= help{"空闲超时（秒）"}]] int idleSeconds                 = 90;
        [[= help{"服务器视距（用于 chunk 淘汰）"}]] int viewDistance = 8;
    };

    struct WorldGetCmd : CommonArgs {
        [[= positional{0}, = help{"x"}]] int x                                 = 0;
        [[= positional{1}, = help{"y"}]] int y                                 = 64;
        [[= positional{2}, = help{"z"}]] int z                                 = 0;
        [[= short_name{'w'}, = help{"等待 chunk 的最长秒数"}]] int waitSeconds = 15;
    };

    struct BotSayCmd : CommonArgs {
        [[= positional{0}, = help{"消息内容"}]] std::string message;
        [[= short_name{'n'}, = help{"重复次数"}]] int repeat             = 1;
        [[= short_name{'i'}, = help{"每次间隔（毫秒）"}]] int intervalMs = 1000;
    };

    struct BotGotoCmd : CommonArgs {
        [[= positional{0}, = help{"x"}]] int x      = 0;
        [[= positional{1}, = help{"y"}]] int y      = 64;
        [[= positional{2}, = help{"z"}]] int z      = 0;
        [[= help{"超时（秒）"}]] int timeoutSeconds = 30;
    };

    struct BotDigCmd : CommonArgs {
        [[= positional{0}, = help{"x"}]] int x                = 0;
        [[= positional{1}, = help{"y"}]] int y                = 64;
        [[= positional{2}, = help{"z"}]] int z                = 0;
        [[= help{"击中的面（0..5）"}]] int face               = 1;
        [[= help{"等待服务器确认的秒数"}]] int timeoutSeconds = 12;
    };

    struct BotPlaceCmd : CommonArgs {
        [[= positional{0}, = help{"x"}]] int x            = 0;
        [[= positional{1}, = help{"y"}]] int y            = 64;
        [[= positional{2}, = help{"z"}]] int z            = 0;
        [[= help{"面（0..5）"}]] int face                 = 1;
        [[= help{"hotbar 槽位（-1=当前槽位）"}]] int slot = -1;
    };

    struct BotLookCmd : CommonArgs {
        [[= positional{0}, = help{"yaw（度，0=+Z 南）"}]] int yaw      = 0;
        [[= positional{1}, = help{"pitch（度，抬头为负）"}]] int pitch = 0;
    };

    struct BotJumpCmd : CommonArgs {};

    struct BotSpawnCmd : CommonArgs {
        [[= positional{0}, = help{"Bot 数量"}]] int count                = 1;
        [[= help{"运行时长（秒）"}]] int seconds                         = 60;
        [[= help{"状态上报间隔（秒）"}]] int reportSeconds               = 10;
        [[= help{"用户名前缀"}]] std::string prefix                      = "MineLinkBot";
        [[= help{"服务器视距（2..32）"}]] int viewDistance               = 8;
        [[= help{"读超时毫秒（1..200），越小越不阻塞"}]] int ioTimeoutMs = 5;
    };

    struct BotShellCmd : CommonArgs {
        [[= help{"进入时预先启动的数量"}]] int count       = 0;
        [[= help{"服务器视距（2..32）"}]] int viewDistance = 8;
        [[= help{"读超时毫秒（1..200）"}]] int ioTimeoutMs = 5;
    };

    using CommandVariant = std::variant<
        AsyncCmd, WorldGetCmd, BotSayCmd, BotGotoCmd, BotDigCmd, BotPlaceCmd, BotLookCmd,
        BotJumpCmd, BotSpawnCmd, BotShellCmd>;

    [[nodiscard]] int runCmd(const AsyncCmd& command);

    [[nodiscard]] int runCmd(const WorldGetCmd& command);

    [[nodiscard]] int runCmd(const BotSayCmd& command);

    [[nodiscard]] int runCmd(const BotGotoCmd& command);

    [[nodiscard]] int runCmd(const BotDigCmd& command);

    [[nodiscard]] int runCmd(const BotPlaceCmd& command);

    [[nodiscard]] int runCmd(const BotLookCmd& command);

    [[nodiscard]] int runCmd(const BotJumpCmd& command);

    [[nodiscard]] int runCmd(const BotSpawnCmd& command);

    [[nodiscard]] int runCmd(const BotShellCmd& command);

}  // namespace minelink::cli
