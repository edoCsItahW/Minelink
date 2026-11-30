// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file block_pos.cpp
 * @author edocsitahw
 * @version 1.0
 * @date 2026/11/30
 * @brief Step 5 单测：`block_dig` / `block_place` 的 Position 打包与解包。
 * @details Position 的位宽是协议常量（x 高 26 / z 中 26 / y 低 12，二补码）。
 *          测试同时验证两件事：
 *          1. **位布局**：用独立算出的期望值断言，防止 pack/unpack 互相自洽地一起写错；
 *          2. **极值往返**：负数与 26/12 位边界必须原样返回，否则挖负坐标的方块会挖错位置。
 * @note 解包函数按"测试/诊断用"存在，因此往返断言是有意义的：它固定了位布局契约。
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
#include <gtest/gtest.h>

import std;
import bot;

namespace {

using namespace minelink::bot;

/// @brief 一组覆盖等价类的坐标：原点、各轴正负、26/12 位边界、世界高度上下限。
struct Sample {
    std::int32_t x;
    std::int32_t y;
    std::int32_t z;
};

inline constexpr Sample samples[] = {
    {0, 0, 0},
    {1, 64, 2},
    {-1, -1, -1},
    {0, -64, 0},              // 世界最低高度（1.18+）
    {100, 320, -200},         // 世界最高高度附近
    {33554431, 2047, -33554432},   // x/z 的 26 位、y 的 12 位边界
    {-33554431, -2048, 33554431},
};

TEST(BotBlockPos, OriginPacksToZero) {
    EXPECT_EQ(packBlockPos(0, 0, 0), std::uint64_t{0});
}

TEST(BotBlockPos, BitLayoutMatchesProtocol) {
    // wiki.vg: ((x & 0x3FFFFFF) << 38) | ((z & 0x3FFFFFF) << 12) | (y & 0xFFF)
    // 取互不相同的三轴值，任何字段错位都会改变结果。
    EXPECT_EQ(packBlockPos(1, 2, 3), (std::uint64_t{1} << 38) | (std::uint64_t{3} << 12) | 2u);
    EXPECT_EQ(packBlockPos(0, 1, 0), std::uint64_t{1});
    EXPECT_EQ(packBlockPos(0, 0, 1), std::uint64_t{1} << 12);
    EXPECT_EQ(packBlockPos(1, 0, 0), std::uint64_t{1} << 38);
}

TEST(BotBlockPos, NegativeValuesUseTwosComplement) {
    // y = -1 → 低 12 位全 1；x/z = -1 → 各自字段全 1。
    constexpr std::uint64_t all_fields_signed_max = (std::uint64_t{0x3FFFFFF} << 38)
                                                  | (std::uint64_t{0x3FFFFFF} << 12) | 0xFFF;
    EXPECT_EQ(packBlockPos(-1, -1, -1), all_fields_signed_max);
}

TEST(BotBlockPos, RoundTripsEverySample) {
    for (const auto& sample : samples) {
        const auto raw     = packBlockPos(sample.x, sample.y, sample.z);
        const auto decoded = unpackBlockPos(raw);

        EXPECT_EQ(decoded[0], sample.x) << "x for {" << sample.x << ',' << sample.y << ','
                                        << sample.z << '}';
        EXPECT_EQ(decoded[1], sample.y) << "y for {" << sample.x << ',' << sample.y << ','
                                        << sample.z << '}';
        EXPECT_EQ(decoded[2], sample.z) << "z for {" << sample.x << ',' << sample.y << ','
                                        << sample.z << '}';
    }
}

TEST(BotBlockPos, FieldBoundariesRoundTrip) {
    // 12 位 y：-2048..2047；26 位 x/z：-33554432..33554431。
    for (std::int32_t y : {std::int32_t{-2048}, std::int32_t{-1}, std::int32_t{0},
                           std::int32_t{2047}}) {
        const auto decoded = unpackBlockPos(packBlockPos(0, y, 0));
        EXPECT_EQ(decoded[1], y);
    }

    for (std::int32_t x : {std::int32_t{-33554432}, std::int32_t{0}, std::int32_t{33554431}}) {
        const auto decoded = unpackBlockPos(packBlockPos(x, 0, 0));
        EXPECT_EQ(decoded[0], x);
    }

    for (std::int32_t z : {std::int32_t{-33554432}, std::int32_t{0}, std::int32_t{33554431}}) {
        const auto decoded = unpackBlockPos(packBlockPos(0, 0, z));
        EXPECT_EQ(decoded[2], z);
    }
}

TEST(BotBlockPos, FieldsDoNotInterfere) {
    // 只改 y 不得影响 x/z 的解码（位段之间是否串位）。
    const auto base    = unpackBlockPos(packBlockPos(7, 64, 9));
    const auto shifted = unpackBlockPos(packBlockPos(7, -64, 9));

    EXPECT_EQ(base[0], shifted[0]);
    EXPECT_EQ(base[2], shifted[2]);
    EXPECT_NE(base[1], shifted[1]);
}

}  // namespace
