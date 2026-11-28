// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file step4.cpp
 * @author edocsitahw
 * @version 1.0
 * @date 2026/11/28
 * @brief Step 4 单测：setBlock / heightmap / 光照 / block_change / multi_block_change / 维度 / 淘汰。
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
#include <gtest/gtest.h>

import std;
import protocol;
import world;

using namespace minelink;
using namespace minelink::world;

namespace {

/// @brief 按协议字节序（大端 / LEB128）拼测试用的字节流。
class Buf {
public:
    [[nodiscard]] std::span<const std::byte> bytes() const noexcept { return data_; }

    void u8(std::uint8_t value) { data_.push_back(static_cast<std::byte>(value)); }

    void u16(std::uint16_t value) {
        data_.push_back(static_cast<std::byte>(value >> 8));
        data_.push_back(static_cast<std::byte>(value));
    }

    void i16(std::int16_t value) { u16(static_cast<std::uint16_t>(value)); }

    void u32(std::uint32_t value) {
        for (int shift = 24; shift >= 0; shift -= 8)
            data_.push_back(static_cast<std::byte>(value >> shift));
    }

    void i32(std::int32_t value) { u32(static_cast<std::uint32_t>(value)); }

    void u64(std::uint64_t value) {
        for (int shift = 56; shift >= 0; shift -= 8)
            data_.push_back(static_cast<std::byte>(value >> shift));
    }

    void varint(std::int32_t value) {
        auto raw = static_cast<std::uint32_t>(value);
        do {
            std::uint8_t byte = static_cast<std::uint8_t>(raw & 0x7Fu);
            raw >>= 7;
            if (raw != 0) byte |= 0x80u;
            u8(byte);
        } while (raw != 0);
    }

    void append(std::span<const std::byte> other) {
        data_.insert(data_.end(), other.begin(), other.end());
    }

private:
    std::vector<std::byte> data_;
};

/// @brief 追加一个方块 section（biome 用单值）。
void putSection(
    Buf& buf, std::uint16_t blockCount, std::uint8_t bits,
    std::span<const std::uint32_t> palette, std::span<const std::uint64_t> data
) {
    buf.u16(blockCount);
    buf.u8(bits);

    if (bits == 0) {
        buf.varint(static_cast<std::int32_t>(palette[0]));
        buf.varint(0);  // single-valued 仍写 data array length
    } else {
        if (bits != 15) {
            buf.varint(static_cast<std::int32_t>(palette.size()));
            for (auto entry : palette) buf.varint(static_cast<std::int32_t>(entry));
        }
        buf.varint(static_cast<std::int32_t>(data.size()));
        for (auto word : data) buf.u64(word);
    }

    buf.u8(0);      // biome bits = 0
    buf.varint(0);  // single biome
    buf.varint(0);  // biome data array length
}

void putSingleValuedSection(Buf& buf, std::uint32_t state, std::uint16_t blockCount = 4096) {
    const std::array<std::uint32_t, 1> palette{state};
    putSection(buf, blockCount, 0, palette, {});
}

void putIndirectSection(
    Buf& buf, std::uint8_t bits, std::span<const std::uint32_t> palette,
    std::span<const std::uint64_t> data, std::uint16_t blockCount = 4096
) {
    putSection(buf, blockCount, bits, palette, data);
}

/// @brief 追加一个 heightmap 的 anonymousNbt compound（单个 WORLD_SURFACE 子项）。
void putHeightmapCompound(
    Buf& buf, std::string_view name, const std::array<std::uint16_t, 256>& values
) {
    buf.u8(10);  // TAG_Compound
    buf.u8(12);  // TAG_LongArray
    buf.u16(static_cast<std::uint16_t>(name.size()));
    for (char ch : name) buf.u8(static_cast<std::uint8_t>(ch));

    buf.u32(37);  // NBT i32 定长
    std::array<std::uint64_t, 37> words{};

    for (std::size_t i = 0; i < values.size(); ++i)
        words[i / 7] |= static_cast<std::uint64_t>(values[i] & 0x1FFu) << ((i % 7) * 9);

    for (auto word : words) buf.u64(word);

    buf.u8(0);  // TAG_End
}

/// @brief 组装 map_chunk 包体到 block entities 为止（后面还要追加光照字段）。
[[nodiscard]] Buf makeChunk(
    std::int32_t chunkX, std::int32_t chunkZ, const Buf& sections, const Buf* heightmaps = nullptr
) {
    Buf packet;
    packet.i32(chunkX);
    packet.i32(chunkZ);

    if (heightmaps != nullptr)
        packet.append(heightmaps->bytes());
    else
        packet.u8(0);  // 无 heightmaps（TAG_End）

    packet.varint(static_cast<std::int32_t>(sections.bytes().size()));
    packet.append(sections.bytes());
    packet.varint(0);  // block entities 数量

    return packet;
}

void appendEmptyLight(Buf& packet) {
    for (int i = 0; i < 4; ++i) packet.varint(0);
    packet.varint(0);
    packet.varint(0);
}

/// @brief 协议 Position：x 高 26、z 中 26、y 低 12。
[[nodiscard]] std::uint64_t packBlockPos(std::int32_t x, std::int32_t y, std::int32_t z) {
    return (static_cast<std::uint64_t>(x & 0x3FFFFFF) << 38)
         | (static_cast<std::uint64_t>(z & 0x3FFFFFF) << 12)
         | static_cast<std::uint64_t>(y & 0xFFF);
}

/// @brief multi_block_change 的 section 位置：x 高 22、z 中 22、y 低 20。
[[nodiscard]] std::uint64_t packSectionPos(std::int32_t x, std::int32_t y, std::int32_t z) {
    return (static_cast<std::uint64_t>(x & 0x3FFFFF) << 42)
         | (static_cast<std::uint64_t>(z & 0x3FFFFF) << 20)
         | static_cast<std::uint64_t>(y & 0xFFFFF);
}

}  // namespace

// ---------------------------------------------------------------------------
// Section 写路径
// ---------------------------------------------------------------------------

TEST(SectionWrite, SingleValuedTurnsIndirect) {
    Buf buf;
    putSingleValuedSection(buf, 1);

    protocol::Reader reader{buf.bytes()};
    Section section;
    ASSERT_TRUE(section.decode(reader));
    ASSERT_EQ(section.bitsPerEntry(), 0);

    ASSERT_TRUE(section.setBlock(1, 2, 3, 2));
    EXPECT_EQ(section.bitsPerEntry(), 4);
    EXPECT_EQ(section.blockState(1, 2, 3), 2u);
    EXPECT_EQ(section.blockState(0, 0, 0), 1u);
    EXPECT_EQ(section.blockCount(), 4096);

    ASSERT_TRUE(section.setBlock(1, 2, 3, 0));
    EXPECT_EQ(section.blockState(1, 2, 3), 0u);
    EXPECT_EQ(section.blockCount(), 4095);
}

TEST(SectionWrite, PaletteGrowsWithinSameBits) {
    Buf buf;

    std::array<std::uint32_t, 2> palette{0, 1};
    std::vector<std::uint64_t> data(256, 0);  // bits=4 → 16 项一个 long，共 256 个 long
    putIndirectSection(buf, 4, palette, data);

    protocol::Reader reader{buf.bytes()};
    Section section;
    ASSERT_TRUE(section.decode(reader));
    ASSERT_EQ(section.bitsPerEntry(), 4);

    ASSERT_TRUE(section.setBlock(0, 0, 0, 5));
    EXPECT_EQ(section.bitsPerEntry(), 4);  // 还有空位，不升位宽
    EXPECT_EQ(section.blockState(0, 0, 0), 5u);
    EXPECT_EQ(section.blockState(1, 0, 0), 0u);
}

TEST(SectionWrite, FullPaletteUpgradesBits) {
    Buf buf;

    std::array<std::uint32_t, 16> palette{};
    for (std::uint32_t i = 0; i < palette.size(); ++i) palette[i] = i;

    std::vector<std::uint64_t> data(256, 0);  // 全部指向 palette[0]
    putIndirectSection(buf, 4, palette, data);

    protocol::Reader reader{buf.bytes()};
    Section section;
    ASSERT_TRUE(section.decode(reader));
    ASSERT_EQ(section.bitsPerEntry(), 4);

    ASSERT_TRUE(section.setBlock(0, 0, 0, 100));
    EXPECT_EQ(section.bitsPerEntry(), 5);
    EXPECT_EQ(section.blockState(0, 0, 0), 100u);
    EXPECT_EQ(section.blockState(1, 0, 0), 0u);
}

TEST(SectionWrite, EightBitsOverflowsToDirect) {
    Buf buf;

    std::vector<std::uint32_t> palette(256);
    for (std::uint32_t i = 0; i < palette.size(); ++i) palette[i] = i;

    std::vector<std::uint64_t> data(512, 0);  // bits=8 → 8 项一个 long，共 512 个 long
    putIndirectSection(buf, 8, palette, data);

    protocol::Reader reader{buf.bytes()};
    Section section;
    ASSERT_TRUE(section.decode(reader));
    ASSERT_EQ(section.bitsPerEntry(), 8);

    ASSERT_TRUE(section.setBlock(0, 0, 0, 300));
    EXPECT_EQ(section.bitsPerEntry(), 15);
    EXPECT_EQ(section.blockState(0, 0, 0), 300u);
    EXPECT_EQ(section.blockState(1, 0, 0), 0u);
}

// ---------------------------------------------------------------------------
// ChunkColumn：setBlock 与 heightmap
// ---------------------------------------------------------------------------

TEST(ChunkColumnWrite, SetBlockUpdatesHeightmap) {
    Buf data;
    putSingleValuedSection(data, 0, 0);

    ChunkColumn column;
    ASSERT_TRUE(column.decode(0, 0, data.bytes(), Dimension{0, 16}));

    EXPECT_EQ(column.heightmap(HeightmapKind::WorldSurface, 3, 7), -1);

    ASSERT_TRUE(column.setBlock(3, 5, 7, 1));
    EXPECT_EQ(column.blockState(3, 5, 7), 1u);
    EXPECT_EQ(column.heightmap(HeightmapKind::WorldSurface, 3, 7), 5);

    ASSERT_TRUE(column.setBlock(3, 5, 7, 0));
    EXPECT_EQ(column.heightmap(HeightmapKind::WorldSurface, 3, 7), -1);
}

TEST(ChunkColumnWrite, SetBlockAboveExistingKeepsHighest) {
    Buf data;
    putSingleValuedSection(data, 0, 0);

    ChunkColumn column;
    ASSERT_TRUE(column.decode(0, 0, data.bytes(), Dimension{0, 16}));

    ASSERT_TRUE(column.setBlock(0, 2, 0, 1));
    ASSERT_TRUE(column.setBlock(0, 9, 0, 1));
    EXPECT_EQ(column.heightmap(HeightmapKind::WorldSurface, 0, 0), 9);

    ASSERT_TRUE(column.setBlock(0, 9, 0, 0));
    EXPECT_EQ(column.heightmap(HeightmapKind::WorldSurface, 0, 0), 2);
}

// ---------------------------------------------------------------------------
// map_chunk：heightmaps / block entities / 光照
// ---------------------------------------------------------------------------

TEST(MapChunkStep4, ReadsAnonymousHeightmaps) {
    std::array<std::uint16_t, 256> values{};
    values[7 * 16 + 3] = 6;  // raw = y - minY + 1 → y = 5（minY = 0）

    Buf heightmaps;
    putHeightmapCompound(heightmaps, "WORLD_SURFACE", values);

    Buf sections;
    putSingleValuedSection(sections, 0, 0);

    Buf packet = makeChunk(0, 0, sections, &heightmaps);
    appendEmptyLight(packet);

    protocol::Reader reader{packet.bytes()};
    ChunkColumn column;
    ASSERT_TRUE(decodeMapChunk(reader, column, Dimension{0, 16}));

    EXPECT_EQ(column.heightmap(HeightmapKind::WorldSurface, 3, 7), 5);
    EXPECT_EQ(column.heightmap(HeightmapKind::WorldSurface, 0, 0), -1);
    EXPECT_EQ(column.dimension().minY, 0);
}

TEST(MapChunkStep4, SkipsBlockEntities) {
    Buf sections;
    putSingleValuedSection(sections, 1);

    Buf packet;
    packet.i32(0);
    packet.i32(0);
    packet.u8(0);  // 无 heightmaps
    packet.varint(static_cast<std::int32_t>(sections.bytes().size()));
    packet.append(sections.bytes());

    packet.varint(1);   // block entity 数量
    packet.u8(0x21);    // x=1, z=2
    packet.i16(5);      // 绝对 y
    packet.varint(3);   // type
    packet.u8(0);       // 空 NBT（TAG_End）
    appendEmptyLight(packet);

    protocol::Reader reader{packet.bytes()};
    ChunkColumn column;
    EXPECT_TRUE(decodeMapChunk(reader, column, Dimension{0, 16}));
    EXPECT_EQ(column.blockState(0, 0, 0), 1u);
}

TEST(LightStep4, DecodesSkyAndBlockArrays) {
    Buf sections;
    putSingleValuedSection(sections, 1);

    Buf packet = makeChunk(0, 0, sections);

    packet.varint(1);  // sky mask
    packet.u64(1ull << 1);
    packet.varint(1);  // block mask
    packet.u64(1ull << 1);
    packet.varint(0);  // empty sky
    packet.varint(0);  // empty block

    packet.varint(1);  // sky 数组数
    packet.varint(2048);
    std::array<std::byte, 2048> sky{};
    sky[0] = std::byte{10};
    packet.append(sky);

    packet.varint(1);  // block 数组数
    packet.varint(2048);
    std::array<std::byte, 2048> block{};
    block[0] = std::byte{5};
    packet.append(block);

    protocol::Reader reader{packet.bytes()};
    ChunkColumn column;
    ASSERT_TRUE(decodeMapChunk(reader, column, Dimension{0, 16}));

    EXPECT_EQ(static_cast<int>(column.skyLight(0, 0, 0)), 10);
    EXPECT_EQ(static_cast<int>(column.skyLight(1, 0, 0)), 0);
    EXPECT_EQ(static_cast<int>(column.blockLight(0, 0, 0)), 5);
}

TEST(LightStep4, MissingSkyMaskMeansFullSky) {
    Buf sections;
    putSingleValuedSection(sections, 1);

    Buf packet = makeChunk(0, 0, sections);
    appendEmptyLight(packet);

    protocol::Reader reader{packet.bytes()};
    ChunkColumn column;
    ASSERT_TRUE(decodeMapChunk(reader, column, Dimension{0, 16}));

    EXPECT_EQ(static_cast<int>(column.skyLight(0, 0, 0)), 15);
    EXPECT_EQ(static_cast<int>(column.blockLight(0, 0, 0)), 0);
}

TEST(LightStep4, UpdateLightOnlyTouchesMaskedSections) {
    Buf sections;
    putSingleValuedSection(sections, 1);

    Buf packet = makeChunk(0, 0, sections);
    appendEmptyLight(packet);

    protocol::Reader reader{packet.bytes()};
    ChunkColumn column;
    ASSERT_TRUE(decodeMapChunk(reader, column, Dimension{0, 16}));
    ASSERT_EQ(static_cast<int>(column.skyLight(0, 0, 0)), 15);

    Buf update;
    update.varint(1);  // sky mask
    update.u64(1ull << 1);
    update.varint(0);  // block mask
    update.varint(0);  // empty sky
    update.varint(0);  // empty block
    update.varint(1);  // sky 数组数
    update.varint(2048);
    std::array<std::byte, 2048> sky{};
    sky[0] = std::byte{3};
    update.append(sky);
    update.varint(0);  // block 数组数

    protocol::Reader updateReader{update.bytes()};
    ASSERT_TRUE(column.applyLight(updateReader));
    EXPECT_EQ(static_cast<int>(column.skyLight(0, 0, 0)), 3);
}

// ---------------------------------------------------------------------------
// WorldModel：chunk / block_change / multi_block_change / 淘汰 / 维度
// ---------------------------------------------------------------------------

TEST(WorldStep4, AppliesChunkAndUpdatesBlockChanges) {
    Buf sections;
    putSingleValuedSection(sections, 1);

    Buf packet = makeChunk(0, 0, sections);
    appendEmptyLight(packet);

    WorldModel world{Dimension{0, 16}};
    ASSERT_TRUE(world.applyChunk(packet.bytes()));
    ASSERT_EQ(world.chunkCount(), 1u);
    EXPECT_EQ(world.blockState(0, 0, 0), 1u);

    Buf change;
    change.u64(packBlockPos(1, 2, 3));
    change.varint(5);
    ASSERT_TRUE(world.applyBlockChange(change.bytes()));

    EXPECT_EQ(world.blockState(1, 2, 3), 5u);
    EXPECT_EQ(world.blockState(0, 0, 0), 1u);
}

TEST(WorldStep4, AppliesMultiBlockChange) {
    Buf sections;
    putSingleValuedSection(sections, 1);
    Buf packet = makeChunk(1, 0, sections);
    appendEmptyLight(packet);

    WorldModel world{Dimension{0, 16}};
    ASSERT_TRUE(world.applyChunk(packet.bytes()));

    Buf changes;
    changes.u64(packSectionPos(1, 0, 0));  // section (1,0,0) → 世界 x = 16..31

    const std::uint32_t record =
        (7u << 12) | (2u << 8) | (4u << 4) | 3u;  // state=7, x=2, z=4, y=3
    changes.varint(1);
    changes.varint(static_cast<std::int32_t>(record));

    ASSERT_TRUE(world.applyMultiBlockChange(changes.bytes()));

    EXPECT_EQ(world.blockState(18, 3, 4), 7u);  // 16 + 2
    EXPECT_EQ(world.blockState(16, 0, 0), 1u);
}

TEST(WorldStep4, AppliesLightByChunkCoordinates) {
    Buf sections;
    putSingleValuedSection(sections, 1);
    Buf packet = makeChunk(0, 0, sections);
    appendEmptyLight(packet);

    WorldModel world{Dimension{0, 16}};
    ASSERT_TRUE(world.applyChunk(packet.bytes()));

    Buf light;
    light.varint(0);  // chunkX
    light.varint(0);  // chunkZ
    light.varint(1);  // sky mask
    light.u64(1ull << 1);
    light.varint(0);  // block mask
    light.varint(0);  // empty sky
    light.varint(0);  // empty block
    light.varint(1);  // sky 数组数
    light.varint(2048);
    std::array<std::byte, 2048> sky{};
    sky[0] = std::byte{7};
    light.append(sky);
    light.varint(0);

    ASSERT_TRUE(world.applyLight(light.bytes()));
    EXPECT_EQ(static_cast<int>(world.skyLight(0, 0, 0)), 7);
}

TEST(WorldStep4, HeightmapQueryUsesWorldCoordinates) {
    std::array<std::uint16_t, 256> values{};
    values[10 * 16 + 2] = 6;  // y = 5（minY = 0）

    Buf heightmaps;
    putHeightmapCompound(heightmaps, "WORLD_SURFACE", values);

    Buf sections;
    putSingleValuedSection(sections, 0, 0);
    Buf packet = makeChunk(0, 0, sections, &heightmaps);
    appendEmptyLight(packet);

    WorldModel world{Dimension{0, 16}};
    ASSERT_TRUE(world.applyChunk(packet.bytes()));

    EXPECT_EQ(world.heightmap(HeightmapKind::WorldSurface, 2, 10), 5);
    EXPECT_EQ(world.heightmap(HeightmapKind::WorldSurface, 2, 9), -1);
}

TEST(WorldStep4, EvictsChunksOutsideRadius) {
    Buf sections;
    putSingleValuedSection(sections, 1);

    WorldModel world{Dimension{0, 16}};
    for (std::int32_t x = 0; x < 3; ++x) {
        Buf packet = makeChunk(x, 0, sections);
        appendEmptyLight(packet);
        ASSERT_TRUE(world.applyChunk(packet.bytes()));
    }

    ASSERT_EQ(world.chunkCount(), 3u);

    EXPECT_EQ(world.evictOutside(0, 0, 1), 1u);  // (2,0) 超出半径 1
    EXPECT_EQ(world.chunkCount(), 2u);
    EXPECT_TRUE(world.hasChunk(0, 0));
    EXPECT_TRUE(world.hasChunk(1, 0));
    EXPECT_FALSE(world.hasChunk(2, 0));
}

TEST(WorldStep4, DimensionSwitchResetsChunks) {
    Buf sections;
    putSingleValuedSection(sections, 1);
    Buf packet = makeChunk(0, 0, sections);
    appendEmptyLight(packet);

    WorldModel world{Dimension{0, 16}};
    ASSERT_TRUE(world.applyChunk(packet.bytes()));
    ASSERT_EQ(world.sectionCount(), 1u);

    world.setDimension(Dimension{0, 256});
    EXPECT_EQ(world.sectionCount(), 16u);
    EXPECT_EQ(world.chunkCount(), 0u);
}

TEST(WorldStep4, DimensionForVanilla) {
    EXPECT_EQ(dimensionFor("minecraft:overworld").minY, -64);
    EXPECT_EQ(dimensionFor("minecraft:overworld").height, 384);
    EXPECT_EQ(dimensionFor("minecraft:the_nether").minY, 0);
    EXPECT_EQ(dimensionFor("minecraft:the_nether").height, 256);
    EXPECT_EQ(dimensionFor("minecraft:the_end").height, 256);
}
