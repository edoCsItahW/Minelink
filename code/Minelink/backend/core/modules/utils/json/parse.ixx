// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file parse.ixx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/28 18:41
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module utils:json_parse;

import std;
import :json_value;

export namespace minelink {

    enum class JsonParseError : std::uint8_t {
        UnexpectedEnd,   ///< 输入提前结束
        UnexpectedChar,  ///< 出现了不该出现的字符
        BadLiteral,      ///< true/false/null 拼写不完整
        BadEscape,       ///< 非法转义
        BadNumber,       ///< 数字格式非法或溢出
        DepthExceeded,   ///< 嵌套过深
        TrailingData,    ///< 顶层值之后还有非空白字符
    };

    std::expected<Json, JsonParseError> parseJson(std::string_view text) noexcept;

}  // namespace minelink
