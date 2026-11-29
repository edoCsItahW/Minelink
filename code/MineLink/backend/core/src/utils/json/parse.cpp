// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file parse.cpp
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/28 18:44
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
module utils;

namespace minelink {

    namespace {

        /// @brief 嵌套深度上限；超过即视为畸形输入。
        inline constexpr int max_json_depth = 64;

        /// @brief 把一个 Unicode 码点写成 UTF-8。
        void appendUtf8(std::string& out, std::uint32_t code) {
            if (code <= 0x7F)
                out.push_back(static_cast<char>(code));
            else if (code <= 0x7FF) {
                out.push_back(static_cast<char>(0xC0 | (code >> 6)));
                out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
            } else if (code <= 0xFFFF) {
                out.push_back(static_cast<char>(0xE0 | (code >> 12)));
                out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
            } else {
                out.push_back(static_cast<char>(0xF0 | (code >> 18)));
                out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
            }
        }

        [[nodiscard]] constexpr bool isDigit(char c) noexcept { return c >= '0' && c <= '9'; }

        [[nodiscard]] constexpr bool isNumberChar(char c) noexcept {
            return isDigit(c) || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E';
        }

        [[nodiscard]] constexpr int hexValue(char c) noexcept {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        }

        /// @brief 递归下降解析器；一个实例只解析一段文本。
        class Parser {
        public:
            explicit Parser(std::string_view text) noexcept
                : text_(text) {}

            [[nodiscard]] std::expected<Json, JsonParseError> document() {
                skipSpace();

                auto value = parseValue();

                if (!value) return std::unexpected(value.error());

                skipSpace();

                if (position_ != text_.size()) return std::unexpected(JsonParseError::TrailingData);

                return value;
            }

        private:
            [[nodiscard]] char peek() const noexcept {
                return position_ < text_.size() ? text_[position_] : '\0';
            }

            void skipSpace() noexcept {
                while (position_ < text_.size()) {
                    const char c = text_[position_];

                    if (c != ' ' && c != '\t' && c != '\n' && c != '\r') break;

                    ++position_;
                }
            }

            [[nodiscard]] std::expected<Json, JsonParseError> parseValue() {
                if (position_ >= text_.size())
                    return std::unexpected(JsonParseError::UnexpectedEnd);

                switch (peek()) {
                    case '{': return parseObject();
                    case '[': return parseArray();
                    case '"': {
                        auto text = parseString();

                        if (!text) return std::unexpected(text.error());

                        return Json(std::move(*text));
                    }
                    case 't': return parseLiteral("true", Json(true));
                    case 'f': return parseLiteral("false", Json(false));
                    case 'n': return parseLiteral("null", Json(nullptr));
                    default: return parseNumber();
                }
            }

            [[nodiscard]] std::expected<Json, JsonParseError> parseLiteral(
                std::string_view literal, Json value
            ) {
                if (text_.substr(position_, literal.size()) != literal)
                    return std::unexpected(JsonParseError::BadLiteral);

                position_ += literal.size();

                return value;
            }

            [[nodiscard]] std::expected<Json, JsonParseError> parseObject() {
                if (++depth_ > max_json_depth)
                    return std::unexpected(JsonParseError::DepthExceeded);

                ++position_;  // '{'

                Json object = Json::object();

                skipSpace();

                if (peek() == '}') {
                    ++position_;
                    --depth_;
                    return object;
                }

                for (;;) {
                    skipSpace();

                    if (peek() != '"') return std::unexpected(JsonParseError::UnexpectedChar);

                    auto key = parseString();

                    if (!key) return std::unexpected(key.error());

                    skipSpace();

                    if (peek() != ':') return std::unexpected(JsonParseError::UnexpectedChar);

                    ++position_;
                    skipSpace();

                    auto value = parseValue();

                    if (!value) return std::unexpected(value.error());

                    object.asObject().insert_or_assign(std::move(*key), std::move(*value));

                    skipSpace();

                    if (peek() == ',') {
                        ++position_;
                        continue;
                    }

                    if (peek() == '}') {
                        ++position_;
                        --depth_;
                        return object;
                    }

                    return std::unexpected(JsonParseError::UnexpectedChar);
                }
            }

            [[nodiscard]] std::expected<Json, JsonParseError> parseArray() {
                if (++depth_ > max_json_depth)
                    return std::unexpected(JsonParseError::DepthExceeded);

                ++position_;  // '['

                Json array = Json::array();

                skipSpace();

                if (peek() == ']') {
                    ++position_;
                    --depth_;
                    return array;
                }

                for (;;) {
                    skipSpace();

                    auto value = parseValue();

                    if (!value) return std::unexpected(value.error());

                    array.asArray().push_back(std::move(*value));

                    skipSpace();

                    if (peek() == ',') {
                        ++position_;
                        continue;
                    }

                    if (peek() == ']') {
                        ++position_;
                        --depth_;
                        return array;
                    }

                    return std::unexpected(JsonParseError::UnexpectedChar);
                }
            }

            [[nodiscard]] std::expected<std::string, JsonParseError> parseString() {
                ++position_;  // '"'

                std::string out;

                while (position_ < text_.size()) {
                    const char c = text_[position_++];

                    if (c == '"') return out;

                    if (c != '\\') {
                        out.push_back(c);
                        continue;
                    }

                    if (position_ >= text_.size())
                        return std::unexpected(JsonParseError::UnexpectedEnd);

                    switch (text_[position_++]) {
                        case '"': out.push_back('"'); break;
                        case '\\': out.push_back('\\'); break;
                        case '/': out.push_back('/'); break;
                        case 'b': out.push_back('\b'); break;
                        case 'f': out.push_back('\f'); break;
                        case 'n': out.push_back('\n'); break;
                        case 'r': out.push_back('\r'); break;
                        case 't': out.push_back('\t'); break;
                        case 'u': {
                            auto code = parseUnicodeEscape();

                            if (!code) return std::unexpected(code.error());

                            appendUtf8(out, *code);
                            break;
                        }
                        default: return std::unexpected(JsonParseError::BadEscape);
                    }
                }

                return std::unexpected(JsonParseError::UnexpectedEnd);
            }

            /// @brief 解析 `\uXXXX`（含代理对），返回码点。
            [[nodiscard]] std::expected<std::uint32_t, JsonParseError> parseUnicodeEscape() {
                auto readHex4 = [this]() -> std::expected<std::uint32_t, JsonParseError> {
                    if (position_ + 4 > text_.size())
                        return std::unexpected(JsonParseError::UnexpectedEnd);

                    std::uint32_t value = 0;

                    for (int i = 0; i < 4; ++i) {
                        const int digit = hexValue(text_[position_ + static_cast<std::size_t>(i)]);

                        if (digit < 0) return std::unexpected(JsonParseError::BadEscape);

                        value = (value << 4) | static_cast<std::uint32_t>(digit);
                    }

                    position_ += 4;

                    return value;
                };

                auto high = readHex4();

                if (!high) return std::unexpected(high.error());

                // 非高代理：直接就是码点。
                if (*high < 0xD800 || *high > 0xDBFF) return *high;

                // 高代理必须跟一个低代理。
                if (position_ + 6 > text_.size() || text_[position_] != '\\'
                    || text_[position_ + 1] != 'u')
                    return std::unexpected(JsonParseError::BadEscape);

                position_ += 2;

                auto low = readHex4();

                if (!low) return std::unexpected(low.error());

                if (*low < 0xDC00 || *low > 0xDFFF)
                    return std::unexpected(JsonParseError::BadEscape);

                return 0x10000 + ((*high - 0xD800) << 10) + (*low - 0xDC00);
            }

            [[nodiscard]] std::expected<Json, JsonParseError> parseNumber() {
                const std::size_t start = position_;

                while (position_ < text_.size() && isNumberChar(text_[position_])) ++position_;

                const std::string_view token = text_.substr(start, position_ - start);

                if (token.empty()) return std::unexpected(JsonParseError::UnexpectedChar);

                const bool integral = token.find_first_of(".eE") == std::string_view::npos;

                const char* const first = token.data();
                const char* const last  = token.data() + token.size();

                if (integral) {
                    std::int64_t value = 0;

                    const auto [ptr, error] = std::from_chars(first, last, value);

                    if (error != std::errc{} || ptr != last)
                        return std::unexpected(JsonParseError::BadNumber);

                    return Json(value);
                }

                double value = 0.0;

                const auto [ptr, error] = std::from_chars(first, last, value);

                if (error != std::errc{} || ptr != last)
                    return std::unexpected(JsonParseError::BadNumber);

                return Json(value);
            }

            std::string_view text_;
            std::size_t position_{0};
            int depth_{0};
        };

    }  // namespace

    std::expected<Json, JsonParseError> parseJson(std::string_view text) noexcept {
        Parser parser{text};

        return parser.document();
    }

}  // namespace minelink
