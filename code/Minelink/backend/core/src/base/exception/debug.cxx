// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file debug.cxx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/26 11:48
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
module base;

import :debug.decl;
import std;

namespace minelink {

    template<DebugLevel L>
    void Console::debug(const std::string& message, bool newline) {
        using enum DebugLevel;

        if (L >= level) {
            if constexpr (L == Info)
                std::cout << "[INFO] " << message;
            else if constexpr (L == Warning)
                std::cout << "[WARNING] " << message;
            else
                std::cerr << "[ERROR] " << message;

            if (newline) std::cout << std::endl;
        }
    }

    template<DebugLevel L>
    void Console::debug(std::string_view message, bool newline) {
        using enum DebugLevel;

        if (L >= level) {
            if constexpr (L == Info)
                std::cout << "[INFO] " << message;
            else if constexpr (L == Warning)
                std::cout << "[WARNING] " << message;
            else
                std::cerr << "[ERROR] " << message;

            if (newline) std::cout << std::endl;
        }
    }

    void Console::log(const std::string& message, bool newline) {
        using enum DebugLevel;
        debug<Info>(message, newline);
    }

    void Console::log(std::string_view message, bool newline) {
        using enum DebugLevel;
        debug<Info>(message, newline);
    }

    void Console::warning(const std::string& message, bool newline) {
        using enum DebugLevel;
        debug<Warning>(message, newline);
    }

    void Console::warning(std::string_view message, bool newline) {
        using enum DebugLevel;
        debug<Warning>(message, newline);
    }

    void Console::error(const std::string& message, bool newline) {
        using enum DebugLevel;
        debug<Error>(message, newline);
    }

    void Console::error(std::string_view message, bool newline) {
        using enum DebugLevel;
        debug<Error>(message, newline);
    }

}  // namespace minelink