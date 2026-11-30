// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file cli_session.impl.ixx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/30 12:34
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module cli:cli_session.impl;

import :cli_session.decl;

export namespace minelink::cli {

    template<typename Self>
    auto& CommandSession::world(this Self& self) noexcept {
        if constexpr (std::is_const_v<Self>)
            return std::as_const(*self.bot_).world();
        else
            return self.bot_->world();
    }

    template<typename Self>
    auto& CommandSession::session(this Self& self) noexcept {
        if constexpr (std::is_const_v<Self>)
            return std::as_const(*self.bot_).session();
        else
            return self.bot_->session();
    }

    template<typename Self>
    auto& CommandSession::bot(this Self& self) noexcept {
        if constexpr (std::is_const_v<Self>)
            return std::as_const(*self.bot_);
        else
            return *self.bot_;
    }

}  // namespace minelink::cli
