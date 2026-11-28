// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file chunk.cpp
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/19 18:31
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
module world;

import std;

namespace minelink::world {

    namespace {

        // ------------------------------------------------------------ 位打包

        [[nodiscard]] std::size_t entryIndex(int x, int y, int z) noexcept {
            const std::size_t size = static_cast<std::size_t>(section_size);

            return (static_cast<std::size_t>(y) * size + static_cast<std::size_t>(z)) * size
                 + static_cast<std::size_t>(x);
        }

        [[nodiscard]] std::size_t expectedLongCount(std::uint8_t bits) noexcept pre(bits > 0) {
            const std::size_t perLong = 64 / bits;

            return (section_volume + perLong - 1) / perLong;
        }

        [[nodiscard]] std::uint32_t readEntry(
            const std::vector<std::uint64_t>& data, std::size_t index, std::uint8_t bits
        ) noexcept pre(bits > 0) {
            const std::size_t perLong   = 64 / bits;
            const std::size_t longIndex = index / perLong;

            if (longIndex >= data.size()) return 0;

            const std::size_t offset = (index % perLong) * bits;
            const std::uint64_t mask = (std::uint64_t{1} << bits) - 1;

            return static_cast<std::uint32_t>((data[longIndex] >> offset) & mask);
        }

        void writeEntry(
            std::vector<std::uint64_t>& data, std::size_t index, std::uint8_t bits,
            std::uint32_t value
        ) noexcept pre(bits > 0) {
            const std::size_t perLong   = 64 / bits;
            const std::size_t longIndex = index / perLong;

            if (longIndex >= data.size()) return;

            const std::size_t offset = (index % perLong) * bits;
            const std::uint64_t mask = (std::uint64_t{1} << bits) - 1;

            data[longIndex] = (data[longIndex] & ~(mask << offset))
                            | ((static_cast<std::uint64_t>(value) & mask) << offset);
        }

        void repack(
            std::vector<std::uint64_t>& data, std::uint8_t oldBits, std::uint8_t newBits
        ) noexcept pre(oldBits > 0) pre(newBits > oldBits) {
            const std::vector<std::uint64_t> previous = std::move(data);

            data.assign(expectedLongCount(newBits), 0);

            for (std::size_t i = 0; i < section_volume; ++i)
                writeEntry(data, i, newBits, readEntry(previous, i, oldBits));
        }

        /// @brief palette 已满（8 bits / 256 项）时转 direct：数据里直接存 block state。
        void convertToDirect(
            std::vector<std::uint64_t>& data, std::uint8_t& bits,
            std::vector<std::uint32_t>& palette
        ) noexcept {
            const std::uint8_t oldBits                  = bits;
            const std::vector<std::uint64_t> previous   = std::move(data);
            const std::vector<std::uint32_t> oldPalette = palette;

            bits = 15;
            palette.clear();
            data.assign(expectedLongCount(15), 0);

            for (std::size_t i = 0; i < section_volume; ++i) {
                const std::uint32_t index = readEntry(previous, i, oldBits);

                if (index < oldPalette.size()) writeEntry(data, i, 15, oldPalette[index]);
            }
        }

        // ------------------------------------------------------------ 方块判定

        [[nodiscard]] bool isAirName(std::string_view name) noexcept {
            return name == "air" || name == "cave_air" || name == "void_air";
        }

        [[nodiscard]] bool isFluidName(std::string_view name) noexcept {
            return name == "water" || name == "lava" || name == "bubble_column";
        }

        [[nodiscard]] bool isLeavesName(std::string_view name) noexcept {
            return name.size() > 7 && name.ends_with("_leaves");
        }

        // TODO: 从 blockCollisionShapes 生成 `solid`，替换这里的近似判定。
        struct HeightmapFlags {
            bool worldSurface{false};
            bool oceanFloor{false};
            bool motionBlocking{false};
            bool motionBlockingNoLeaves{false};
        };

        [[nodiscard]] HeightmapFlags heightmapFlags(std::uint32_t state) noexcept {
            const std::string_view name = blockName(state);

            const bool air    = isAirName(name);
            const bool fluid  = isFluidName(name);
            const bool leaves = isLeavesName(name);
            const bool solid  = !air && !fluid;
            const bool motion = solid || fluid;

            return HeightmapFlags{!air, !air && !fluid, motion, motion && !leaves};
        }

        [[nodiscard]] bool occupies(const HeightmapFlags& flags, HeightmapKind kind) noexcept {
            switch (kind) {
                case HeightmapKind::WorldSurface: return flags.worldSurface;
                case HeightmapKind::OceanFloor: return flags.oceanFloor;
                case HeightmapKind::MotionBlocking: return flags.motionBlocking;
                case HeightmapKind::MotionBlockingNoLeaves: return flags.motionBlockingNoLeaves;
            }

            return false;
        }

        // 通用读取

        [[nodiscard]] bool skipBytes(protocol::Reader& reader, std::size_t bytes) noexcept {
            while (bytes >= 8) {
                if (!reader.read<std::uint64_t>()) return false;

                bytes -= 8;
            }

            while (bytes != 0) {
                if (!reader.read<std::uint8_t>()) return false;

                --bytes;
            }

            return true;
        }

        [[nodiscard]] bool skipNbtString(protocol::Reader& reader) noexcept {
            const auto length = reader.read<std::uint16_t>();

            if (!length) return false;

            return skipBytes(reader, *length);
        }

        [[nodiscard]] bool skipNbtPayload(
            protocol::Reader& reader, std::uint8_t type, int depth
        ) noexcept {
            if (depth > 64) return false;  // 防畸形数据递归爆炸

            switch (type) {
                case 0: return true;  // TAG_End
                case 1: return skipBytes(reader, 1);
                case 2: return skipBytes(reader, 2);
                case 3: return skipBytes(reader, 4);
                case 4: return skipBytes(reader, 8);
                case 5: return skipBytes(reader, 4);
                case 6: return skipBytes(reader, 8);

                case 7: {  // ByteArray
                    const auto count = reader.read<std::uint32_t>();

                    if (!count || static_cast<std::size_t>(*count) > reader.remaining())
                        return false;

                    return skipBytes(reader, *count);
                }

                case 8: return skipNbtString(reader);

                case 9: {  // List
                    const auto elementType = reader.read<std::uint8_t>();
                    const auto count       = reader.read<std::uint32_t>();

                    if (!elementType || !count) return false;

                    if (*elementType == 0) return *count == 0;

                    if (static_cast<std::size_t>(*count) > reader.remaining()) return false;

                    for (std::uint32_t i = 0; i < *count; ++i)
                        if (!skipNbtPayload(reader, *elementType, depth + 1)) return false;

                    return true;
                }

                case 10: {  // Compound
                    for (;;) {
                        const auto childType = reader.read<std::uint8_t>();

                        if (!childType) return false;

                        if (*childType == 0) return true;

                        if (!skipNbtString(reader)) return false;

                        if (!skipNbtPayload(reader, *childType, depth + 1)) return false;
                    }
                }

                case 11: {  // IntArray
                    const auto count = reader.read<std::uint32_t>();

                    if (!count || static_cast<std::size_t>(*count) > reader.remaining() / 4)
                        return false;

                    return skipBytes(reader, static_cast<std::size_t>(*count) * 4u);
                }

                case 12: {  // LongArray
                    const auto count = reader.read<std::uint32_t>();

                    if (!count || static_cast<std::size_t>(*count) > reader.remaining() / 8)
                        return false;

                    return skipBytes(reader, static_cast<std::size_t>(*count) * 8u);
                }

                default: return false;
            }
        }

        [[nodiscard]] bool skipAnonymousNbt(protocol::Reader& reader) noexcept {
            const auto type = reader.read<std::uint8_t>();

            if (!type) return false;

            if (*type == 0) return true;

            return skipNbtPayload(reader, *type, 0);
        }

        [[nodiscard]] bool readDataArrayLength(
            protocol::Reader& reader, std::uint8_t bits, std::int32_t& length
        ) noexcept {
            const auto value = reader.read<std::int32_t>();

            if (!value || *value < 0) return false;

            if (bits == 0) return *value == 0;

            length = *value;

            return true;
        }

        [[nodiscard]] bool skipBiomes(protocol::Reader& reader) noexcept {
            const auto bits = reader.read<std::uint8_t>();

            if (!bits) return false;

            if (*bits <= 3 && *bits != 0) {
                const auto paletteCount = reader.read<std::int32_t>();

                if (!paletteCount || *paletteCount <= 0 || *paletteCount > (1 << *bits))
                    return false;

                for (std::int32_t i = 0; i < *paletteCount; ++i)
                    if (!reader.read<std::int32_t>()) return false;
            }

            if (*bits == 0) {
                const auto biome = reader.read<std::int32_t>();  // 单值

                if (!biome) return false;
            }

            std::int32_t length = 0;

            if (!readDataArrayLength(reader, *bits, length)) return false;

            return skipBytes(reader, static_cast<std::size_t>(length) * 8u);
        }

        // heightmap

        inline constexpr std::size_t heightmap_bits     = 9;
        inline constexpr std::size_t heightmap_per_long = 64 / heightmap_bits;
        inline constexpr std::size_t heightmap_long_count =
            (heightmap_entries + heightmap_per_long - 1) / heightmap_per_long;

        [[nodiscard]] std::optional<HeightmapKind> heightmapKindFromName(
            std::string_view name
        ) noexcept {
            if (name == "WORLD_SURFACE") return HeightmapKind::WorldSurface;

            if (name == "OCEAN_FLOOR") return HeightmapKind::OceanFloor;

            if (name == "MOTION_BLOCKING") return HeightmapKind::MotionBlocking;

            if (name == "MOTION_BLOCKING_NO_LEAVES") return HeightmapKind::MotionBlockingNoLeaves;

            return std::nullopt;
        }

        [[nodiscard]] bool readHeightmaps(
            protocol::Reader& reader,
            std::array<std::array<std::uint16_t, heightmap_entries>, heightmap_count>& out
        ) noexcept {
            out = {};

            const auto type = reader.read<std::uint8_t>();

            if (!type) return false;

            if (*type == 0) return true;  // 无 heightmaps

            if (*type != 10) return skipNbtPayload(reader, *type, 1);

            for (;;) {
                const auto tag = reader.read<std::uint8_t>();

                if (!tag) return false;

                if (*tag == 0) return true;

                const auto nameLength = reader.read<std::uint16_t>();

                if (!nameLength) return false;

                const auto nameBytes = reader.take(*nameLength);

                if (!nameBytes) return false;

                const std::string_view name{
                    reinterpret_cast<const char*>(nameBytes->data()), nameBytes->size()
                };

                const auto kind = heightmapKindFromName(name);

                if (*tag != 12 || !kind) {
                    if (!skipNbtPayload(reader, *tag, 1)) return false;

                    continue;
                }

                const auto rawCount = reader.read<std::uint32_t>();  // NBT i32 定长 4 字节

                if (!rawCount) return false;

                if (std::bit_cast<std::int32_t>(*rawCount)
                    != static_cast<std::int32_t>(heightmap_long_count))
                    return false;

                std::array<std::uint64_t, heightmap_long_count> words{};

                for (auto& word : words) {
                    const auto value = reader.read<std::uint64_t>();

                    if (!value) return false;

                    word = *value;
                }

                auto& values = out[static_cast<std::size_t>(*kind)];

                for (std::size_t i = 0; i < heightmap_entries; ++i) {
                    const std::size_t word   = i / heightmap_per_long;
                    const std::size_t offset = (i % heightmap_per_long) * heightmap_bits;

                    values[i] = static_cast<std::uint16_t>((words[word] >> offset) & 0x1FFu);
                }
            }
        }

        // 光照

        struct LightMask {
            std::array<std::uint64_t, 4> words{};
            std::int32_t wordCount{0};

            [[nodiscard]] bool test(int bit) const noexcept {
                const int word = bit / 64;

                return word < wordCount
                    && ((words[static_cast<std::size_t>(word)] >> (bit % 64)) & 1u) != 0;
            }
        };

        [[nodiscard]] bool readLightMask(protocol::Reader& reader, LightMask& mask) noexcept {
            const auto count = reader.read<std::int32_t>();

            if (!count || *count < 0 || *count > static_cast<std::int32_t>(mask.words.size()))
                return false;

            mask.wordCount = *count;

            for (std::int32_t i = 0; i < *count; ++i) {
                const auto word = reader.read<std::uint64_t>();

                if (!word) return false;

                mask.words[static_cast<std::size_t>(i)] = *word;
            }

            return true;
        }

        [[nodiscard]] bool readLightArrays(
            protocol::Reader& reader, const LightMask& mask,
            std::vector<std::unique_ptr<SectionLight>>& out, std::size_t sectionCount
        ) noexcept {
            const auto count = reader.read<std::int32_t>();

            if (!count || *count < 0 || *count > 64) return false;

            int bit = -1;

            for (std::int32_t i = 0; i < *count; ++i) {
                do { ++bit; } while (bit < 256 && !mask.test(bit));

                if (bit >= 256) return false;

                const auto length = reader.read<std::int32_t>();

                if (!length || std::bit_cast<std::uint32_t>(*length) != light_array_bytes)
                    return false;

                const auto bytes = reader.take(light_array_bytes);

                if (!bytes) return false;

                const int section = bit - 1;  // bit 0 是"世界下方"，不对应任何 section

                if (section >= 0 && static_cast<std::size_t>(section) < sectionCount) {
                    auto light = std::make_unique<SectionLight>();

                    std::memcpy(light->nibbles.data(), bytes->data(), light_array_bytes);

                    out[static_cast<std::size_t>(section)] = std::move(light);
                }
            }

            return true;
        }

        [[nodiscard]] std::uint8_t lightNibble(
            const SectionLight& light, int x, int y, int z
        ) noexcept {
            const std::size_t index   = entryIndex(x, y, z);
            const std::uint8_t packed = light.nibbles[index / 2];

            return (index & 1u) != 0 ? static_cast<std::uint8_t>(packed >> 4)
                                     : static_cast<std::uint8_t>(packed & 0x0F);
        }

    }  // namespace

    // Section

    bool Section::readBlockCount(protocol::Reader& reader) noexcept {
        const auto count = reader.read<std::uint16_t>();

        if (!count) return false;

        blockCount_ = static_cast<std::int16_t>(*count);

        return true;
    }

    bool Section::readBits(protocol::Reader& reader) noexcept {
        const auto bits = reader.read<std::uint8_t>();

        if (!bits) return false;

        bits_ = *bits;

        return bits_ == 0 || bits_ == 15 || (bits_ >= 4 && bits_ <= 8);
    }

    bool Section::readPalette(protocol::Reader& reader) noexcept {
        palette_.clear();

        if (bits_ == 0) {
            const auto state = reader.read<std::int32_t>();

            if (!state || *state < 0) return false;

            palette_.push_back(static_cast<std::uint32_t>(*state));

            return true;
        }

        if (bits_ == 15) return true;  // direct：没有 palette 字段

        const auto paletteCount = reader.read<std::int32_t>();

        if (!paletteCount || *paletteCount <= 0 || *paletteCount > (1 << bits_)) return false;

        palette_.reserve(static_cast<std::size_t>(*paletteCount));

        for (std::int32_t i = 0; i < *paletteCount; ++i) {
            const auto entry = reader.read<std::int32_t>();

            if (!entry || *entry < 0) return false;

            palette_.push_back(static_cast<std::uint32_t>(*entry));
        }

        return true;
    }

    bool Section::readDataArray(protocol::Reader& reader) noexcept {
        data_.clear();

        std::int32_t length = 0;

        if (!readDataArrayLength(reader, bits_, length)) return false;

        if (bits_ == 0) return true;  // 单值：长度必须为 0，已由上面校验

        if (length <= 0 || static_cast<std::size_t>(length) != expectedLongCount(bits_))
            return false;

        data_.resize(static_cast<std::size_t>(length));

        for (auto& word : data_) {
            const auto value = reader.read<std::uint64_t>();

            if (!value) return false;

            word = *value;
        }

        return true;
    }

    bool Section::decode(protocol::Reader& reader) noexcept {
        return readBlockCount(reader) && readBits(reader) && readPalette(reader)
            && readDataArray(reader) && skipBiomes(reader);
    }

    std::uint32_t Section::blockState(int x, int y, int z) const noexcept {
        if (x < 0 || x >= section_size || y < 0 || y >= section_size || z < 0 || z >= section_size)
            return 0;

        if (bits_ == 0) return palette_.empty() ? 0 : palette_[0];

        const std::uint32_t value = readEntry(data_, entryIndex(x, y, z), bits_);

        if (bits_ == 15) return value;

        return value < palette_.size() ? palette_[value] : 0;
    }

    bool Section::setBlock(int x, int y, int z, std::uint32_t state) noexcept {
        if (x < 0 || x >= section_size || y < 0 || y >= section_size || z < 0 || z >= section_size)
            return false;

        const std::size_t index      = entryIndex(x, y, z);
        const std::uint32_t oldState = blockState(x, y, z);

        if (oldState == state) return true;

        if (bits_ == 0) {
            // 单值 palette：就地升成 4-bit 间接，旧值占 0、新值占 1。
            data_.assign(expectedLongCount(4), 0);

            palette_.clear();
            palette_.push_back(oldState);
            palette_.push_back(state);

            bits_ = 4;

            writeEntry(data_, index, 4, 1);
        } else if (bits_ == 15) {
            writeEntry(data_, index, 15, state);
        } else {
            const auto found = std::find(palette_.begin(), palette_.end(), state);

            if (found != palette_.end()) {
                writeEntry(
                    data_, index, bits_, static_cast<std::uint32_t>(found - palette_.begin())
                );
            } else if (palette_.size() < (std::size_t{1} << bits_)) {
                palette_.push_back(state);

                writeEntry(data_, index, bits_, static_cast<std::uint32_t>(palette_.size() - 1));
            } else if (bits_ < 8) {
                repack(data_, bits_, static_cast<std::uint8_t>(bits_ + 1));

                ++bits_;
                palette_.push_back(state);

                writeEntry(data_, index, bits_, static_cast<std::uint32_t>(palette_.size() - 1));
            } else {
                convertToDirect(data_, bits_, palette_);

                writeEntry(data_, index, 15, state);
            }
        }

        const bool wasAir = isAirName(blockName(oldState));
        const bool isAir  = isAirName(blockName(state));

        if (wasAir != isAir)
            blockCount_ = static_cast<std::int16_t>(blockCount_ + (isAir ? -1 : 1));

        return true;
    }

    std::int16_t Section::blockCount() const noexcept { return blockCount_; }

    std::uint8_t Section::bitsPerEntry() const noexcept { return bits_; }

    std::size_t Section::paletteSize() const noexcept { return palette_.size(); }

    // ChunkColumn

    bool ChunkColumn::decode(
        std::int32_t chunkX, std::int32_t chunkZ, std::span<const std::byte> data,
        Dimension dimension
    ) noexcept {
        protocol::Reader reader{data};

        return decodeFrom(reader, chunkX, chunkZ, dimension);
    }

    bool ChunkColumn::decodeFrom(
        protocol::Reader& reader, std::int32_t chunkX, std::int32_t chunkZ, Dimension dimension
    ) noexcept {
        const std::int32_t count = dimension.sectionCount();

        if (count <= 0 || count > max_sections_per_column) return false;

        std::vector<Section> sections(static_cast<std::size_t>(count));

        for (auto& section : sections)
            if (!section.decode(reader)) return false;

        sections_  = std::move(sections);
        chunkX_    = chunkX;
        chunkZ_    = chunkZ;
        dimension_ = dimension;

        heightmaps_ = {};
        skyLightFull_.assign(static_cast<std::size_t>(count), 0);

        skyLight_.clear();
        skyLight_.resize(static_cast<std::size_t>(count));

        blockLight_.clear();
        blockLight_.resize(static_cast<std::size_t>(count));

        return true;
    }

    std::uint32_t ChunkColumn::blockState(int x, int y, int z) const noexcept {
        if (y < 0 || x < 0 || x >= section_size || z < 0 || z >= section_size) return 0;

        const auto sectionIndex = static_cast<std::size_t>(y / section_size);

        if (sectionIndex >= sections_.size()) return 0;

        return sections_[sectionIndex].blockState(x, y % section_size, z);
    }

    bool ChunkColumn::setBlock(int x, int y, int z, std::uint32_t state) noexcept {
        if (y < 0 || x < 0 || x >= section_size || z < 0 || z >= section_size) return false;

        const auto sectionIndex = static_cast<std::size_t>(y / section_size);

        if (sectionIndex >= sections_.size()) return false;

        const std::uint32_t oldState = blockState(x, y, z);

        if (!sections_[sectionIndex].setBlock(x, y % section_size, z, state)) return false;

        if (oldState != state) updateHeightmaps(x, y, z, oldState, state);

        return true;
    }

    std::int32_t ChunkColumn::chunkX() const noexcept { return chunkX_; }

    std::int32_t ChunkColumn::chunkZ() const noexcept { return chunkZ_; }

    Dimension ChunkColumn::dimension() const noexcept { return dimension_; }

    std::size_t ChunkColumn::sectionCount() const noexcept { return sections_.size(); }

    std::int32_t ChunkColumn::heightmap(HeightmapKind kind, int x, int z) const noexcept {
        if (x < 0 || x >= section_size || z < 0 || z >= section_size) return dimension_.minY - 1;

        const std::uint16_t raw = heightmaps_[static_cast<std::size_t>(kind)]
                                             [static_cast<std::size_t>(z * section_size + x)];

        return raw == 0 ? dimension_.minY - 1
                        : static_cast<std::int32_t>(raw) - 1 + dimension_.minY;
    }

    std::uint8_t ChunkColumn::skyLight(int x, int y, int z) const noexcept {
        if (y < 0 || x < 0 || x >= section_size || z < 0 || z >= section_size) return 0;

        const auto sectionIndex = static_cast<std::size_t>(y / section_size);

        if (sectionIndex >= sections_.size()) return 0;

        if (!skyLight_[sectionIndex]) return skyLightFull_[sectionIndex] != 0 ? 15 : 0;

        return lightNibble(*skyLight_[sectionIndex], x, y % section_size, z);
    }

    std::uint8_t ChunkColumn::blockLight(int x, int y, int z) const noexcept {
        if (y < 0 || x < 0 || x >= section_size || z < 0 || z >= section_size) return 0;

        const auto sectionIndex = static_cast<std::size_t>(y / section_size);

        if (sectionIndex >= sections_.size() || !blockLight_[sectionIndex]) return 0;

        return lightNibble(*blockLight_[sectionIndex], x, y % section_size, z);
    }

    bool ChunkColumn::applyLight(protocol::Reader& reader) noexcept {
        return decodeLight(reader, true);
    }

    bool ChunkColumn::decodeLight(protocol::Reader& reader, bool update) noexcept {
        LightMask skyMask;
        LightMask blockMask;
        LightMask emptySkyMask;
        LightMask emptyBlockMask;

        if (!readLightMask(reader, skyMask) || !readLightMask(reader, blockMask)
            || !readLightMask(reader, emptySkyMask) || !readLightMask(reader, emptyBlockMask))
            return false;

        for (std::size_t section = 0; section < sections_.size(); ++section) {
            const int bit = static_cast<int>(section) + 1;  // bit 0 = 世界下方多出的一层

            if (!update) {
                // 新 chunk：不在 sky mask 也不在 empty mask 的 section 是满天空光。
                skyLightFull_[section] = (!skyMask.test(bit) && !emptySkyMask.test(bit)) ? 1 : 0;

                continue;
            }

            // update_light：只改 mask 覆盖的 section，其余保持不变。
            if (skyMask.test(bit)) {
                skyLightFull_[section] = 0;
            } else if (emptySkyMask.test(bit)) {
                skyLight_[section].reset();
                skyLightFull_[section] = 0;
            }

            if (emptyBlockMask.test(bit)) blockLight_[section].reset();
        }

        return readLightArrays(reader, skyMask, skyLight_, sections_.size())
            && readLightArrays(reader, blockMask, blockLight_, sections_.size());
    }

    void ChunkColumn::updateHeightmaps(
        int x, int y, int z, std::uint32_t oldState, std::uint32_t newState
    ) noexcept {
        const HeightmapFlags oldFlags = heightmapFlags(oldState);
        const HeightmapFlags newFlags = heightmapFlags(newState);

        const std::size_t index = static_cast<std::size_t>(z * section_size + x);

        for (std::size_t kind = 0; kind < heightmap_count; ++kind) {
            const auto kindValue = static_cast<HeightmapKind>(kind);

            const bool oldOccupies = occupies(oldFlags, kindValue);
            const bool newOccupies = occupies(newFlags, kindValue);

            if (oldOccupies == newOccupies) continue;

            auto& raw = heightmaps_[kind][index];

            // raw 存的是局部 y + 1；0 表示该列无占用。
            const std::int32_t currentLocal = raw == 0 ? -1 : static_cast<std::int32_t>(raw) - 1;

            if (newOccupies && y > currentLocal) {
                raw = static_cast<std::uint16_t>(y + 1);
            } else if (oldOccupies && y == currentLocal) {
                // 删掉的是本列最高点：向下重扫，找新的最高占用方块。
                std::int32_t found = -1;

                for (int scan = y - 1; scan >= 0; --scan) {
                    if (occupies(heightmapFlags(blockState(x, scan, z)), kindValue)) {
                        found = scan;
                        break;
                    }
                }

                raw = found < 0 ? 0 : static_cast<std::uint16_t>(found + 1);
            }
        }
    }

    bool ChunkColumn::skipBlockEntities(protocol::Reader& reader) noexcept {
        const auto count = reader.read<std::int32_t>();

        if (!count || *count < 0 || *count > 4096) return false;

        for (std::int32_t i = 0; i < *count; ++i) {
            if (!reader.read<std::uint8_t>()) return false;   // packed x/z
            if (!reader.read<std::uint16_t>()) return false;  // 定长 i16 y
            if (!reader.read<std::int32_t>()) return false;   // VarInt type
            if (!skipAnonymousNbt(reader)) return false;      // NBT（可为 TAG_End）
        }

        return true;
    }

    bool decodeMapChunk(
        protocol::Reader& reader, ChunkColumn& column, Dimension dimension
    ) noexcept {
        constexpr std::int32_t max_chunk_data_bytes = 8 * 1024 * 1024;

        if (dimension.sectionCount() <= 0 || dimension.sectionCount() > max_sections_per_column)
            return false;

        const auto rawX = reader.read<std::uint32_t>();  // 定长 4 字节大端
        const auto rawZ = reader.read<std::uint32_t>();

        if (!rawX || !rawZ) return false;

        const std::int32_t chunkX = std::bit_cast<std::int32_t>(*rawX);
        const std::int32_t chunkZ = std::bit_cast<std::int32_t>(*rawZ);

        std::array<std::array<std::uint16_t, heightmap_entries>, heightmap_count> heightmaps{};

        if (!readHeightmaps(reader, heightmaps)) return false;

        const auto dataLength = reader.read<std::int32_t>();

        if (!dataLength || *dataLength <= 0 || *dataLength > max_chunk_data_bytes) return false;

        const auto data = reader.take(static_cast<std::size_t>(*dataLength));

        if (!data) return false;

        protocol::Reader sectionReader{*data};

        if (!column.decodeFrom(sectionReader, chunkX, chunkZ, dimension)) return false;

        // data 段可能因 MC-131684 带多余 padding；解完 section 后剩余字节直接忽略。
        if (!column.skipBlockEntities(reader)) return false;

        column.heightmaps_ = heightmaps;

        return column.decodeLight(reader, false);
    }

}  // namespace minelink::world
