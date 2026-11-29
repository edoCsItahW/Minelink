// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file index.cxx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/19 18:19
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module world;

export import :chunk;
export import :model;
export import :registry;
export import :dimension;

// 注意：**不要** `export import :block_table;`。那张 1058 项的 constexpr 表
// 只有 `registry` 的实现单元需要（它已经私有 import），export 出去会把整张表
// 带进每个 importer 的 BMI。
