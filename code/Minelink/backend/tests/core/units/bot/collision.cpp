// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file collision.cpp
 * @author edocsitahw
 * @version 1.0
 * @date 2026/11/30
 * @brief Step 5 单测：玩家 AABB 与方块立方体的相交判定。
 * @details 这里固定两条物理约定，它们是行走/站立不抖的前提：
 *          1. **相切不算相交**：脚底 y 恰好等于方块顶面时，人站在上面而不是卡在里面；
 *          2. **半宽 0.3**：0.6 格宽的碰撞箱，贴边时相切不判碰撞、越过 1e-4 才判。
 *          写错任何一条，`Bot::step()` 会表现成"落地瞬间被弹起"或"永远走不进一格宽的缝"。
 * @note 边界用例直接构造 `Aabb`（而不是经 `playerAabb` 累加），避免 `63.2 + 1.8`
 *       这类浮点累加的舍入误差把"相切"变成"相交"，让用例失去意义。
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
#include <gtest/gtest.h>

import std;
import bot;

namespace {

using namespace minelink::bot;

/// @brief 玩家碰撞箱尺寸（MC 1.20.4：宽 0.6、高 1.8、眼高 1.62）。
TEST(BotCollision, PlayerDimensions) {
    EXPECT_DOUBLE_EQ(player_half_width, 0.3);
    EXPECT_DOUBLE_EQ(player_height, 1.8);
    EXPECT_DOUBLE_EQ(eye_height, 1.62);
}

TEST(BotCollision, AabbIsCenteredOnFeet) {
    const Aabb box = playerAabb(Vec3{10.0, 64.0, 20.0});

    EXPECT_DOUBLE_EQ(box.minX, 9.7);
    EXPECT_DOUBLE_EQ(box.maxX, 10.3);
    EXPECT_DOUBLE_EQ(box.minY, 64.0);
    EXPECT_DOUBLE_EQ(box.maxY, 65.8);
    EXPECT_DOUBLE_EQ(box.minZ, 19.7);
    EXPECT_DOUBLE_EQ(box.maxZ, 20.3);
}

TEST(BotCollision, StandingOnBlockTopIsNotACollision) {
    // 站在方块 (0,0,0) 的顶面：脚底 1.0 = 方块上表面，相切不算相交。
    const Aabb box = playerAabb(Vec3{0.5, 1.0, 0.5});

    EXPECT_FALSE(intersects(box, 0, 0, 0));
    EXPECT_FALSE(intersects(box, 0, 0, 0) || intersects(box, 0, 0, 0));  // 稳定：同一输入同结果
}

TEST(BotCollision, BodyBlockIsACollision) {
    // 同一个站姿，身体所在的上方方块必须判碰撞。
    const Aabb box = playerAabb(Vec3{0.5, 1.0, 0.5});

    EXPECT_TRUE(intersects(box, 0, 1, 0));
    EXPECT_TRUE(intersects(box, 0, 2, 0));   // 头顶附近（2.8 > 2.0）
    EXPECT_FALSE(intersects(box, 0, 3, 0));  // 再高一格已超出 1.8
}

TEST(BotCollision, SideTouchIsNotACollision) {
    // 人在 x=1.3：minX 恰好 1.0，与 x=0 的方块相切。
    const Aabb touching = playerAabb(Vec3{1.3, 0.0, 0.5});
    EXPECT_FALSE(intersects(touching, 0, 0, 0));

    // 再靠近 1e-4 就真的重叠了。
    const Aabb overlapping = playerAabb(Vec3{1.2999, 0.0, 0.5});
    EXPECT_TRUE(intersects(overlapping, 0, 0, 0));
}

TEST(BotCollision, TouchingFacesAreExclusive) {
    // 六个面各自相切一次（用手工 Aabb 保证相等是精确的）。
    const Aabb box{0.0, 0.0, 0.0, 1.0, 1.0, 1.0};

    EXPECT_FALSE(intersects(box, -1, 0, 0));  // -X 面
    EXPECT_FALSE(intersects(box, 1, 0, 0));   // +X 面
    EXPECT_FALSE(intersects(box, 0, -1, 0));  // -Y 面
    EXPECT_FALSE(intersects(box, 0, 1, 0));   // +Y 面
    EXPECT_FALSE(intersects(box, 0, 0, -1));  // -Z 面
    EXPECT_FALSE(intersects(box, 0, 0, 1));   // +Z 面

    // 与 box 自身重合一格 → 必须相交。
    EXPECT_TRUE(intersects(box, 0, 0, 0));
}

TEST(BotCollision, OneBlockGapIsPassable) {
    // 两堵墙之间恰好一格空位：0.6 宽的人站在正中，两侧都相切、都不碰。
    const Aabb centered = playerAabb(Vec3{0.5, 1.0, 0.5});

    EXPECT_FALSE(intersects(centered, -1, 1, 0));  // 左墙
    EXPECT_FALSE(intersects(centered, 1, 1, 0));   // 右墙
}

TEST(BotCollision, NegativeCoordinatesBindTheSameWay) {
    // 方块 (-1,0,-1) 占 [-1,0]×[0,1]×[-1,0]；人站在 x=z=0.3 时与它的两个侧面相切。
    const Aabb touching = playerAabb(Vec3{0.3, 0.0, 0.3});
    EXPECT_FALSE(intersects(touching, -1, 0, -1));

    // 越过相切面 0.01 格就应当判碰撞。
    const Aabb overlapping = playerAabb(Vec3{0.29, 0.0, 0.29});
    EXPECT_TRUE(intersects(overlapping, -1, 0, -1));
}

}  // namespace
