// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file chunk.cxx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/19 18:18
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module world:chunk;

import std;
import protocol;
import :dimension;

export namespace minelink::world {

    inline constexpr std::size_t light_array_bytes = 2048;

    inline constexpr std::size_t heightmap_entries = 256;

    inline constexpr std::size_t heightmap_count = 4;

    enum class HeightmapKind : std::uint8_t {
        WorldSurface           = 0,
        OceanFloor             = 1,
        MotionBlocking         = 2,
        MotionBlockingNoLeaves = 3,
    };

    class Section {
    public:
        [[nodiscard]] bool decode(protocol::Reader& reader) noexcept;

        [[nodiscard]] std::uint32_t blockState(int x, int y, int z) const noexcept;

        [[nodiscard]] bool setBlock(int x, int y, int z, std::uint32_t state) noexcept;

        [[nodiscard]] std::int16_t blockCount() const noexcept;

        [[nodiscard]] std::uint8_t bitsPerEntry() const noexcept;

        [[nodiscard]] std::size_t paletteSize() const noexcept;

    private:
        // 解码拆成"协议概念"，不是按行数拆；每步只有一个变化原因。
        [[nodiscard]] bool readBlockCount(protocol::Reader& reader) noexcept;

        [[nodiscard]] bool readBits(protocol::Reader& reader) noexcept;

        [[nodiscard]] bool readPalette(protocol::Reader& reader) noexcept;

        [[nodiscard]] bool readDataArray(protocol::Reader& reader) noexcept;

        std::int16_t blockCount_{0};
        std::uint8_t bits_{0};
        std::vector<std::uint32_t> palette_;
        std::vector<std::uint64_t> data_;
    };

    struct SectionLight {
        std::array<std::uint8_t, light_array_bytes> nibbles{};
    };

    class ChunkColumn {
    public:
        [[nodiscard]] bool decode(
            std::int32_t chunkX, std::int32_t chunkZ, std::span<const std::byte> data,
            Dimension dimension
        ) noexcept;

        [[nodiscard]] bool decodeFrom(
            protocol::Reader& reader, std::int32_t chunkX, std::int32_t chunkZ, Dimension dimension
        ) noexcept;

        [[nodiscard]] std::uint32_t blockState(int x, int y, int z) const noexcept;

        [[nodiscard]] bool setBlock(int x, int y, int z, std::uint32_t state) noexcept;

        [[nodiscard]] std::int32_t chunkX() const noexcept;

        [[nodiscard]] std::int32_t chunkZ() const noexcept;

        [[nodiscard]] Dimension dimension() const noexcept;

        [[nodiscard]] std::size_t sectionCount() const noexcept;

        [[nodiscard]] std::int32_t heightmap(HeightmapKind kind, int x, int z) const noexcept;

        [[nodiscard]] std::uint8_t skyLight(int x, int y, int z) const noexcept;

        [[nodiscard]] std::uint8_t blockLight(int x, int y, int z) const noexcept;

        [[nodiscard]] bool applyLight(protocol::Reader& reader) noexcept;

    private:
        friend bool decodeMapChunk(
            protocol::Reader& reader, ChunkColumn& column, Dimension dimension
        ) noexcept;

        [[nodiscard]] bool skipBlockEntities(protocol::Reader& reader) noexcept;

        [[nodiscard]] bool decodeLight(protocol::Reader& reader, bool update) noexcept;

        void updateHeightmaps(
            int x, int y, int z, std::uint32_t oldState, std::uint32_t newState
        ) noexcept;

        std::int32_t chunkX_{0};
        std::int32_t chunkZ_{0};
        Dimension dimension_{};

        std::vector<Section> sections_;

        std::array<std::array<std::uint16_t, heightmap_entries>, heightmap_count> heightmaps_{};

        std::vector<std::uint8_t> skyLightFull_;

        std::vector<std::unique_ptr<SectionLight>> skyLight_;
        std::vector<std::unique_ptr<SectionLight>> blockLight_;
    };

    [[nodiscard]] bool decodeMapChunk(
        protocol::Reader& reader, ChunkColumn& column, Dimension dimension
    ) noexcept;

}  // namespace minelink::world
