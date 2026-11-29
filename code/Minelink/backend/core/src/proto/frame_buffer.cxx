// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file frame_buffer.cxx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/28 16:18
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
module protocol;

import std;

namespace minelink::protocol {

    FrameBuffer::FrameBuffer(std::size_t capacity) noexcept
        : storage_(capacity == 0 ? 1 : capacity) {}

    std::span<std::byte> FrameBuffer::writable() noexcept {
        return std::span<std::byte>{storage_.data() + length_, storage_.size() - length_};
    }

    void FrameBuffer::commit(std::size_t bytes) noexcept {
        const std::size_t room = storage_.size() - length_;

        length_ += bytes > room ? room : bytes;
    }

    std::span<const std::byte> FrameBuffer::data() const noexcept {
        return std::span<const std::byte>{storage_.data(), length_};
    }

    std::size_t FrameBuffer::size() const noexcept { return length_; }

    std::size_t FrameBuffer::capacity() const noexcept { return storage_.size(); }

    void FrameBuffer::consume(std::size_t bytes) noexcept {
        if (bytes >= length_) {
            length_ = 0;
            return;
        }

        std::memmove(storage_.data(), storage_.data() + bytes, length_ - bytes);

        length_ -= bytes;
    }

    void FrameBuffer::clear() noexcept { length_ = 0; }

}  // namespace minelink::protocol
