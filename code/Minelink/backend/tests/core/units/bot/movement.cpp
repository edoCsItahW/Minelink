// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file movement.cpp
 * @author edocsitahw
 * @version 1.0
 * @date 2026/11/30
 * @brief Step 5 单测：移动几何纯函数（朝向角 / 俯仰角 / 归一化 / 夹取）。
 * @details 这些函数"算错就到处错"：yaw 差一个象限会让 bot 走向反方向，pitch 符号反了
 *          会让 dig 打在地面。测试按 MC 的角度约定写死期望值，**不从实现反推**，
 *          这样实现改约定时测试必须失败。
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
#include <gtest/gtest.h>

import std;
import bot;

namespace {

using namespace minelink::bot;

using std::abs;

/// @brief 容差：float 由 double 转换而来，1e-4 度足够区分象限错误（错就是 90 度级别）。
inline constexpr float angle_tolerance = 1e-4f;

// ---------------------------------------------------------------------------
// yawTo：MC 约定 0° = +Z（南）、90° = -X（西）、-90° = +X（东）、±180° = -Z（北）
// ---------------------------------------------------------------------------

TEST(BotYaw, CardinalDirections) {
    EXPECT_NEAR(yawTo(0.0, 1.0), 0.0f, angle_tolerance);     // 目标在正南
    EXPECT_NEAR(yawTo(-1.0, 0.0), 90.0f, angle_tolerance);   // 目标在正西
    EXPECT_NEAR(yawTo(1.0, 0.0), -90.0f, angle_tolerance);   // 目标在正东
    EXPECT_NEAR(abs(yawTo(0.0, -1.0)), 180.0f, angle_tolerance);  // 正北落在 ±180
}

TEST(BotYaw, Diagonals) {
    EXPECT_NEAR(yawTo(1.0, 1.0), -45.0f, angle_tolerance);    // 东南
    EXPECT_NEAR(yawTo(-1.0, 1.0), 45.0f, angle_tolerance);    // 西南
    EXPECT_NEAR(yawTo(1.0, -1.0), -135.0f, angle_tolerance);  // 东北
    EXPECT_NEAR(yawTo(-1.0, -1.0), 135.0f, angle_tolerance);  // 西北
}

TEST(BotYaw, ScaleInvariant) {
    // 朝向只取决于方向：放大 1000 倍结果不变（防止有人把 atan2 参数弄反成比例）。
    EXPECT_NEAR(yawTo(-1000.0, 0.0), yawTo(-1.0, 0.0), angle_tolerance);
    EXPECT_NEAR(yawTo(0.0, 1000.0), 0.0f, angle_tolerance);
}

TEST(BotYaw, ZeroVectorIsZero) {
    EXPECT_NEAR(yawTo(0.0, 0.0), 0.0f, angle_tolerance);
}

TEST(BotYaw, AlwaysWithinHalfTurn) {
    for (int degrees = -355; degrees <= 355; degrees += 5) {
        const double radians = static_cast<double>(degrees) * std::numbers::pi / 180.0;
        const float yaw      = yawTo(-std::sin(radians), std::cos(radians));

        EXPECT_LE(abs(yaw), 180.0f) << "degrees=" << degrees;
    }
}

// ---------------------------------------------------------------------------
// pitchTo：抬头为负、低头为正；水平距离趋零时夹到 ±90
// ---------------------------------------------------------------------------

TEST(BotPitch, HorizontalIsZero) {
    EXPECT_NEAR(pitchTo(0.0, 5.0), 0.0f, angle_tolerance);
}

TEST(BotPitch, UpIsNegativeAndDownIsPositive) {
    EXPECT_NEAR(pitchTo(1.0, 1.0), -45.0f, angle_tolerance);   // 抬头 45°
    EXPECT_NEAR(pitchTo(-1.0, 1.0), 45.0f, angle_tolerance);   // 低头 45°
}

TEST(BotPitch, DegenerateHorizontalCases) {
    // 水平距离为 0 时 atan2 会返回 ±90°；符号由 dy 决定，且必须落在 [-90, 90]。
    EXPECT_NEAR(pitchTo(3.0, 0.0), -90.0f, angle_tolerance);
    EXPECT_NEAR(pitchTo(-3.0, 0.0), 90.0f, angle_tolerance);
    EXPECT_NEAR(pitchTo(0.0, 0.0), -90.0f, angle_tolerance);  // dy >= 0 归到抬头
}

TEST(BotPitch, NeverExceedsRightAngle) {
    for (double dy : {-100.0, -1.0, -0.001, 0.0, 0.001, 1.0, 100.0})
        for (double horizontal : {0.0, 1e-9, 1e-6, 0.5, 1e6})
            EXPECT_LE(abs(pitchTo(dy, horizontal)), 90.0f) << "dy=" << dy << " h=" << horizontal;
}

// ---------------------------------------------------------------------------
// wrapYaw / clampPitch
// ---------------------------------------------------------------------------

TEST(BotYawWrap, NormalizesIntoHalfTurn) {
    EXPECT_NEAR(wrapYaw(0.0f), 0.0f, angle_tolerance);
    EXPECT_NEAR(wrapYaw(370.0f), 10.0f, angle_tolerance);
    EXPECT_NEAR(wrapYaw(-370.0f), -10.0f, angle_tolerance);
    EXPECT_NEAR(wrapYaw(719.0f), -1.0f, angle_tolerance);
    EXPECT_NEAR(wrapYaw(720.0f), 0.0f, angle_tolerance);
}

TEST(BotYawWrap, HalfTurnBoundary) {
    // remainder 的边界行为：±180 保持绝对值不变，超过半圈才翻到另一侧。
    EXPECT_NEAR(abs(wrapYaw(180.0f)), 180.0f, angle_tolerance);
    EXPECT_NEAR(wrapYaw(190.0f), -170.0f, angle_tolerance);
    EXPECT_NEAR(wrapYaw(-190.0f), 170.0f, angle_tolerance);
}

TEST(BotPitchClamp, BoundariesAndOverflow) {
    EXPECT_FLOAT_EQ(clampPitch(0.0f), 0.0f);
    EXPECT_FLOAT_EQ(clampPitch(45.0f), 45.0f);
    EXPECT_FLOAT_EQ(clampPitch(90.0f), 90.0f);
    EXPECT_FLOAT_EQ(clampPitch(-90.0f), -90.0f);
    EXPECT_FLOAT_EQ(clampPitch(91.0f), 90.0f);
    EXPECT_FLOAT_EQ(clampPitch(-91.0f), -90.0f);
    EXPECT_FLOAT_EQ(clampPitch(1e9f), 90.0f);
    EXPECT_FLOAT_EQ(clampPitch(-1e9f), -90.0f);
}

}  // namespace
