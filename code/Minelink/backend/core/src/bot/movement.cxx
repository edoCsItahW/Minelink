// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file movement.cxx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/29 16:09
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
module bot;

import std;

namespace minelink::bot {

    float yawTo(double dx, double dz) noexcept {
        const double yaw = std::atan2(-dx, dz) * 180.0 / std::numbers::pi;
        return static_cast<float>(std::remainder(yaw, 360.0));
    }

    float pitchTo(double dy, double horizontal) noexcept {
        if (horizontal < 1e-9) return dy >= 0.0 ? -90.0f : 90.0f;

        const double pitch = -std::atan2(dy, horizontal) * 180.0 / std::numbers::pi;
        return static_cast<float>(std::clamp(pitch, -90.0, 90.0));
    }

    float wrapYaw(float yaw) noexcept {
        const double wrapped = std::remainder(static_cast<double>(yaw), 360.0);
        return static_cast<float>(wrapped);
    }

    float clampPitch(float pitch) noexcept { return std::clamp(pitch, -90.0f, 90.0f); }

}  // namespace minelink::bot
