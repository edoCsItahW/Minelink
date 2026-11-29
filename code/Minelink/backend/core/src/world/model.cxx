// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file model.cxx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/19 19:10
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
module world;

import std;

namespace minelink::world {

    namespace {

        /// @brief 向下取整的整数除法（负数也要落到正确的 chunk）。
        [[nodiscard]] constexpr std::int32_t floorDiv(
            std::int32_t value, std::int32_t divisor
        ) noexcept pre(divisor > 0) {
            const std::int32_t quotient = value / divisor;

            return quotient - (value % divisor < 0 ? 1 : 0);
        }

        /// @brief 把低 `bits` 位按二补码符号扩展成 int64。
        [[nodiscard]] constexpr std::int64_t signExtend(
            std::uint64_t value, unsigned bits
        ) noexcept pre(bits > 0) {
            const std::uint64_t sign = std::uint64_t{1} << (bits - 1);

            return static_cast<std::int64_t>((value ^ sign) - sign);
        }

        /// @brief 解码协议 Position：x 高 26 位、z 中 26 位、y 低 12 位，均为二补码。
        void decodeBlockPos(
            std::uint64_t raw, std::int32_t& x, std::int32_t& y, std::int32_t& z
        ) noexcept {
            x = static_cast<std::int32_t>(std::bit_cast<std::int64_t>(raw) >> 38);
            y = static_cast<std::int32_t>(std::bit_cast<std::int64_t>(raw << 52) >> 52);
            z = static_cast<std::int32_t>(std::bit_cast<std::int64_t>(raw << 26) >> 38);
        }

        /// @brief 解码 multi_block_change 的 section 位置：x 高 22、z 中 22、y 低 20。
        void decodeSectionPos(
            std::uint64_t raw, std::int32_t& x, std::int32_t& y, std::int32_t& z
        ) noexcept {
            x = static_cast<std::int32_t>(signExtend(raw >> 42, 22));
            z = static_cast<std::int32_t>(signExtend((raw >> 20) & 0x3FFFFF, 22));
            y = static_cast<std::int32_t>(signExtend(raw & 0xFFFFF, 20));
        }

        /// @brief 解一条 multi_block_change 记录：`state << 12 | x << 8 | z << 4 | y`。
        struct BlockRecord {
            std::uint32_t state{};
            std::int32_t x{};
            std::int32_t y{};
            std::int32_t z{};
        };

        [[nodiscard]] BlockRecord decodeBlockRecord(
            std::uint32_t packed, std::int32_t sectionX, std::int32_t sectionY,
            std::int32_t sectionZ
        ) noexcept {
            return BlockRecord{
                .state = packed >> 12,
                .x     = sectionX * section_size + static_cast<std::int32_t>((packed >> 8) & 0xF),
                .y     = sectionY * section_size + static_cast<std::int32_t>(packed & 0xF),
                .z     = sectionZ * section_size + static_cast<std::int32_t>((packed >> 4) & 0xF),
            };
        }

    }  // namespace

    std::size_t ChunkKeyHash::operator()(const ChunkKey& key) const noexcept {
        const auto x = static_cast<std::uint64_t>(static_cast<std::uint32_t>(key.x));
        const auto z = static_cast<std::uint64_t>(static_cast<std::uint32_t>(key.z));

        return static_cast<std::size_t>((x << 32) ^ z);
    }

    WorldModel::WorldModel(Dimension dimension) noexcept
        : dimension_(dimension.height > 0 ? dimension : Dimension{}) {}

    void WorldModel::setDimension(Dimension dimension) noexcept {
        const Dimension safe = dimension.height > 0 ? dimension : Dimension{};

        if (safe.minY == dimension_.minY && safe.height == dimension_.height) return;

        dimension_ = safe;

        chunks_.clear();
    }

    std::size_t WorldModel::sectionCount() const noexcept {
        return static_cast<std::size_t>(dimension_.sectionCount());
    }

    bool WorldModel::applyChunk(std::span<const std::byte> packetBody) noexcept {
        protocol::Reader reader{packetBody};

        ChunkColumn column;

        if (!decodeMapChunk(reader, column, dimension_)) {
            ++failed_;

            return false;
        }

        chunks_.insert_or_assign(ChunkKey{column.chunkX(), column.chunkZ()}, std::move(column));

        ++applied_;

        return true;
    }

    bool WorldModel::applyBlockChange(std::span<const std::byte> packetBody) noexcept {
        protocol::Reader reader{packetBody};

        const auto raw   = reader.read<std::uint64_t>();
        const auto state = reader.read<std::int32_t>();  // VarInt

        if (!raw || !state || *state < 0) return false;

        std::int32_t x = 0;
        std::int32_t y = 0;
        std::int32_t z = 0;

        decodeBlockPos(*raw, x, y, z);

        return setBlockAt(x, y, z, static_cast<std::uint32_t>(*state));
    }

    bool WorldModel::applyMultiBlockChange(std::span<const std::byte> packetBody) noexcept {
        protocol::Reader reader{packetBody};

        const auto raw = reader.read<std::uint64_t>();

        if (!raw) return false;

        std::int32_t sectionX = 0;
        std::int32_t sectionY = 0;
        std::int32_t sectionZ = 0;

        decodeSectionPos(*raw, sectionX, sectionY, sectionZ);

        const auto count = reader.read<std::int32_t>();  // VarInt

        if (!count || *count < 0 || *count > 4096) return false;

        for (std::int32_t i = 0; i < *count; ++i) {
            const auto packed = reader.read<std::int32_t>();

            if (!packed || *packed < 0) return false;

            const BlockRecord record = decodeBlockRecord(
                static_cast<std::uint32_t>(*packed), sectionX, sectionY, sectionZ
            );

            // 未加载的 chunk 收不到它的 change 也正常；不作为错误。
            (void)setBlockAt(record.x, record.y, record.z, record.state);
        }

        return true;
    }

    bool WorldModel::applyLight(std::span<const std::byte> packetBody) noexcept {
        protocol::Reader reader{packetBody};

        const auto chunkX = reader.read<std::int32_t>();  // VarInt
        const auto chunkZ = reader.read<std::int32_t>();

        if (!chunkX || !chunkZ) return false;

        ChunkColumn* column = chunkAt(*chunkX, *chunkZ);

        if (column == nullptr) return true;  // 未加载：忽略即可

        return column->applyLight(reader);
    }

    std::uint32_t WorldModel::blockState(
        std::int32_t x, std::int32_t y, std::int32_t z
    ) const noexcept {
        if (!dimension_.contains(y)) return 0;

        const std::int32_t chunkX = floorDiv(x, section_size);
        const std::int32_t chunkZ = floorDiv(z, section_size);

        const ChunkColumn* column = chunkAt(chunkX, chunkZ);

        if (column == nullptr) return 0;

        return column->blockState(
            x - chunkX * section_size, dimension_.toLocalY(y), z - chunkZ * section_size
        );
    }

    std::string_view WorldModel::blockName(
        std::int32_t x, std::int32_t y, std::int32_t z
    ) const noexcept {
        return world::blockName(blockState(x, y, z));
    }

    std::int32_t WorldModel::heightmap(
        HeightmapKind kind, std::int32_t x, std::int32_t z
    ) const noexcept {
        const std::int32_t chunkX = floorDiv(x, section_size);
        const std::int32_t chunkZ = floorDiv(z, section_size);

        const ChunkColumn* column = chunkAt(chunkX, chunkZ);

        if (column == nullptr) return dimension_.minY - 1;

        return column->heightmap(kind, x - chunkX * section_size, z - chunkZ * section_size);
    }

    std::uint8_t WorldModel::skyLight(
        std::int32_t x, std::int32_t y, std::int32_t z
    ) const noexcept {
        if (!dimension_.contains(y)) return 0;

        const std::int32_t chunkX = floorDiv(x, section_size);
        const std::int32_t chunkZ = floorDiv(z, section_size);

        const ChunkColumn* column = chunkAt(chunkX, chunkZ);

        if (column == nullptr) return 0;

        return column->skyLight(
            x - chunkX * section_size, dimension_.toLocalY(y), z - chunkZ * section_size
        );
    }

    std::uint8_t WorldModel::blockLight(
        std::int32_t x, std::int32_t y, std::int32_t z
    ) const noexcept {
        if (!dimension_.contains(y)) return 0;

        const std::int32_t chunkX = floorDiv(x, section_size);
        const std::int32_t chunkZ = floorDiv(z, section_size);

        const ChunkColumn* column = chunkAt(chunkX, chunkZ);

        if (column == nullptr) return 0;

        return column->blockLight(
            x - chunkX * section_size, dimension_.toLocalY(y), z - chunkZ * section_size
        );
    }

    bool WorldModel::hasChunk(std::int32_t chunkX, std::int32_t chunkZ) const noexcept {
        return chunks_.contains(ChunkKey{chunkX, chunkZ});
    }

    std::size_t WorldModel::chunkCount() const noexcept { return chunks_.size(); }

    Dimension WorldModel::dimension() const noexcept { return dimension_; }

    std::size_t WorldModel::evictOutside(
        std::int32_t centerChunkX, std::int32_t centerChunkZ, std::int32_t radius
    ) noexcept {
        if (radius < 0) radius = 0;

        std::size_t removed = 0;

        for (auto it = chunks_.begin(); it != chunks_.end();) {
            const std::int32_t dx = it->first.x - centerChunkX;
            const std::int32_t dz = it->first.z - centerChunkZ;

            if (dx > radius || dx < -radius || dz > radius || dz < -radius) {
                it = chunks_.erase(it);

                ++removed;
            } else
                ++it;
        }

        return removed;
    }

    std::size_t WorldModel::appliedChunks() const noexcept { return applied_; }

    std::size_t WorldModel::failedChunks() const noexcept { return failed_; }

    ChunkColumn* WorldModel::chunkAt(std::int32_t chunkX, std::int32_t chunkZ) noexcept {
        const auto it = chunks_.find(ChunkKey{chunkX, chunkZ});

        return it == chunks_.end() ? nullptr : &it->second;
    }

    const ChunkColumn* WorldModel::chunkAt(
        std::int32_t chunkX, std::int32_t chunkZ
    ) const noexcept {
        const auto it = chunks_.find(ChunkKey{chunkX, chunkZ});

        return it == chunks_.end() ? nullptr : &it->second;
    }

    bool WorldModel::setBlockAt(
        std::int32_t x, std::int32_t y, std::int32_t z, std::uint32_t state
    ) noexcept {
        if (!dimension_.contains(y)) return false;

        const std::int32_t chunkX = floorDiv(x, section_size);
        const std::int32_t chunkZ = floorDiv(z, section_size);

        ChunkColumn* column = chunkAt(chunkX, chunkZ);

        if (column == nullptr) return false;

        return column->setBlock(
            x - chunkX * section_size, dimension_.toLocalY(y), z - chunkZ * section_size, state
        );
    }

}  // namespace minelink::world