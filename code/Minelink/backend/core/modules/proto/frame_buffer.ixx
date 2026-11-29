// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file frame_buffer.ixx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/28 16:17
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module protocol:frame_buffer;

import std;

export namespace minelink::protocol {

    class FrameBuffer {
    public:
        explicit FrameBuffer(std::size_t capacity) noexcept;

        [[nodiscard]] std::span<std::byte> writable() noexcept;

        void commit(std::size_t bytes) noexcept;

        [[nodiscard]] std::span<const std::byte> data() const noexcept;

        [[nodiscard]] std::size_t size() const noexcept;

        [[nodiscard]] std::size_t capacity() const noexcept;

        void consume(std::size_t bytes) noexcept;

        void clear() noexcept;

    private:
        std::vector<std::byte> storage_;
        std::size_t length_{0};
    };

}  // namespace minelink::protocol
