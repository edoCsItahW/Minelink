// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file debug.decl.ixx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/26 10:37
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module base:debug.decl;

import std;

export namespace minelink {

    enum class DebugLevel { None, Info, Warning, Error };

    struct Console {
        static DebugLevel level;

        template<DebugLevel L = DebugLevel::Info>
        static void debug(const std::string& message, bool newline = true);

        template<DebugLevel L = DebugLevel::Info>
        static void debug(std::string_view message, bool newline = true);

        static void log(const std::string& message, bool newline = true);

        static void log(std::string_view message, bool newline = true);

        static void warning(const std::string& message, bool newline = true);

        static void warning(std::string_view message, bool newline = true);

        static void error(const std::string& message, bool newline = true);

        static void error(std::string_view message, bool newline = true);
    };

}  // namespace minelink
