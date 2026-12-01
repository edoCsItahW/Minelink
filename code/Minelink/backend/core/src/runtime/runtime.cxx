// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file runtime.cxx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/30 21:36
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
module runtime;

import net;

namespace minelink::runtime {

    namespace {

        using clock = std::chrono::steady_clock;

        /// @brief 退避上限：再慢也不能让重置的 Bot 等超过 1 分钟。
        inline constexpr auto backoff_cap = std::chrono::milliseconds{60'000};

        /// @brief 还"可能回到 Online"的状态；`Stopped`/`Failed` 不算。
        [[nodiscard]] bool isAlive(BotLifecycle lifecycle) noexcept {
            return lifecycle == BotLifecycle::Created || lifecycle == BotLifecycle::Connecting
                || lifecycle == BotLifecycle::Online || lifecycle == BotLifecycle::Restarting;
        }

    }  // namespace

    struct Runtime::Slot {
        BotId id{};
        bot::BotConfig config{};
        std::unique_ptr<bot::Bot> bot{};
        BotLifecycle lifecycle{BotLifecycle::Created};
        std::uint32_t restarts{0};
        clock::time_point nextRestartAt{};
        clock::time_point connectingSince{};
    };

    Watchdog::Watchdog(std::uint32_t maxRestarts, std::chrono::milliseconds baseBackoff) noexcept
        : maxRestarts_(maxRestarts)
        , baseBackoff_(baseBackoff) {}

    std::optional<std::chrono::milliseconds> Watchdog::onFailure(
        std::uint32_t& restarts
    ) const noexcept {
        if (restarts >= maxRestarts_) return std::nullopt;

        ++restarts;

        // 1x, 2x, 4x, 8x, 16x, 32x，再大就撞到 backoff_cap（默认 2s → 64s > 60s）。
        const auto shift   = std::min<std::uint32_t>(restarts - 1, 5);
        const auto backoff = baseBackoff_ * (1u << shift);

        return backoff > backoff_cap ? backoff_cap : backoff;
    }

    void Watchdog::onRecovered(std::uint32_t& restarts) noexcept { restarts = 0; }

    std::uint32_t Watchdog::maxRestarts() const noexcept { return maxRestarts_; }

    Runtime::Runtime(RuntimeConfig config)
        : config_(config)
        , watchdog_(config.maxRestarts, config.restartBackoff) {
        slots_.reserve(config_.maxBots);
        handles_.reserve(config_.maxBots);
        polled_.reserve(config_.maxBots);
        readable_.resize(config_.maxBots);
    }

    Runtime::~Runtime() { stopAll(); }

    std::expected<BotId, SpawnError> Runtime::spawn(bot::BotConfig config) {
        if (slots_.size() >= config_.maxBots) return std::unexpected{SpawnError::TooManyBots};

        auto slot    = std::make_unique<Slot>();
        slot->id     = nextId_;
        slot->config = std::move(config);

        if (!connect(*slot)) return std::unexpected{SpawnError::ConnectFailed};

        ++nextId_;
        index_[slot->id] = slots_.size();
        slots_.push_back(std::move(slot));

        return slots_.back()->id;
    }

    bool Runtime::start(BotId id) {
        auto* slot = find(id);
        if (!slot) return false;

        // 只有终态才允许手动拉起；运行中的 Slot 重复 start 会打断正在进行的登录。
        if (slot->lifecycle != BotLifecycle::Stopped && slot->lifecycle != BotLifecycle::Failed)
            return false;

        slot->restarts = 0;

        return connect(*slot);
    }

    bool Runtime::stop(BotId id) {
        auto* slot = find(id);
        if (!slot || slot->lifecycle == BotLifecycle::Stopped) return false;

        slot->bot.reset();  // ~Bot → ~LoginSession 会先 FIN 再关闭
        slot->lifecycle     = BotLifecycle::Stopped;
        slot->nextRestartAt = {};

        return true;
    }

    void Runtime::stopAll() {
        // 先对所有连接统一发 FIN，再逐个析构：~LoginSession 会等对端 FIN（预算 300ms），
        // 逐个"发 FIN→等 FIN"串起来会是 N × 300ms（100 Bot 就是半分钟）。
        for (auto& slot : slots_)
            if (slot->bot) slot->bot->shutdownSend();

        for (auto& slot : slots_) {
            slot->bot.reset();
            slot->lifecycle     = BotLifecycle::Stopped;
            slot->nextRestartAt = {};
        }
    }

    std::optional<BotSnapshot> Runtime::snapshot(BotId id) const {
        const auto* slot = find(id);
        if (!slot) return std::nullopt;

        return snapshotOf(*slot);
    }

    std::vector<BotSnapshot> Runtime::snapshots() const {
        std::vector<BotSnapshot> out;
        out.reserve(slots_.size());

        for (const auto& slot : slots_) out.push_back(snapshotOf(*slot));

        return out;
    }

    std::size_t Runtime::active() const noexcept {
        std::size_t count = 0;

        for (const auto& slot : slots_)
            if (isAlive(slot->lifecycle)) ++count;

        return count;
    }

    void Runtime::pollOnce() {
        const auto now = clock::now();

        if (nextTickAt_ == clock::time_point{}) nextTickAt_ = now + config_.tickInterval;

        // 等到"下一个 tick"或 ioWaitBudget 二者更早的那个。
        auto wait = std::chrono::duration_cast<std::chrono::milliseconds>(nextTickAt_ - now);

        if (wait < std::chrono::milliseconds::zero()) wait = std::chrono::milliseconds::zero();
        if (wait > config_.ioWaitBudget) wait = config_.ioWaitBudget;

        pumpReadable(wait);

        const auto afterIo = clock::now();
        if (afterIo < nextTickAt_) return;

        const auto tickStarted = clock::now();

        advanceAll(afterIo);
        serviceRestarts(afterIo);

        ++ticks_;
        lastTickCost_ =
            std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - tickStarted);

        nextTickAt_ += config_.tickInterval;

        // 落后超过一整格：说明上一轮被阻塞（或进程被挂起），直接对齐，不追帧。
        if (nextTickAt_ <= afterIo) nextTickAt_ = afterIo + config_.tickInterval;
    }

    void Runtime::run(std::chrono::milliseconds duration) {
        const auto deadline = clock::now() + duration;

        while (clock::now() < deadline && active() != 0) pollOnce();
    }

    const RuntimeConfig& Runtime::config() const noexcept { return config_; }

    std::uint64_t Runtime::ticks() const noexcept { return ticks_; }

    std::chrono::milliseconds Runtime::lastTickCost() const noexcept { return lastTickCost_; }

    Runtime::Slot* Runtime::find(BotId id) noexcept {
        const auto it = index_.find(id);

        return it == index_.end() ? nullptr : slots_[it->second].get();
    }

    const Runtime::Slot* Runtime::find(BotId id) const noexcept {
        const auto it = index_.find(id);

        return it == index_.end() ? nullptr : slots_[it->second].get();
    }

    bool Runtime::connect(Slot& slot) {
        slot.bot.reset();
        slot.lifecycle     = BotLifecycle::Connecting;
        slot.nextRestartAt = {};

        slot.bot = bot::Bot::open(slot.config);

        if (!slot.bot || !slot.bot->start()) {
            fail(slot, clock::now());

            return false;
        }

        return true;
    }

    void Runtime::fail(Slot& slot, clock::time_point now) {
        slot.bot.reset();

        const auto backoff = watchdog_.onFailure(slot.restarts);

        if (!backoff) {
            slot.lifecycle     = BotLifecycle::Failed;
            slot.nextRestartAt = {};

            return;
        }

        slot.lifecycle     = BotLifecycle::Restarting;
        slot.nextRestartAt = now + *backoff;
    }

    void Runtime::pumpReadable(std::chrono::milliseconds waitBudget) {
        handles_.clear();
        polled_.clear();

        for (auto& slot : slots_) {
            if (!slot->bot) continue;

            const auto handle = slot->bot->nativeHandle();
            if (handle < 0) continue;

            handles_.push_back(handle);
            polled_.push_back(slot.get());
        }

        readable_.assign(handles_.size(), 0);  // assign 复用已分配的容量

        if (handles_.empty()) {
            // 没有在线连接时别空转：睡到下一个 tick 边界。
            std::this_thread::sleep_for(waitBudget);

            return;
        }

        const auto ready = net::waitReadable(handles_, waitBudget, readable_);

        if (ready < 0) {
            const auto now = clock::now();

            for (auto* slot : polled_)
                if (slot->bot) fail(*slot, now);

            return;
        }

        if (ready == 0) return;

        const auto now = clock::now();

        for (std::size_t i = 0; i < polled_.size(); ++i) {
            if (readable_[i] == 0) continue;

            auto& slot = *polled_[i];
            if (!slot.bot) continue;

            if (!slot.bot->pump()) {
                fail(slot, now);

                continue;
            }

            if (slot.lifecycle != BotLifecycle::Online && slot.bot->joined()) {
                slot.lifecycle = BotLifecycle::Online;
                Watchdog::onRecovered(slot.restarts);
            }
        }
    }

    void Runtime::advanceAll(clock::time_point now) {
        for (auto& slot : slots_) {
            if (!slot->bot) continue;

            advanceOne(*slot, now);
        }
    }

    void Runtime::advanceOne(Slot& slot, clock::time_point now) {
        if (!slot.bot->advance(now)) {
            fail(slot, now);

            return;
        }

        // Join Game 是在 pump() 里解析的；提升为 Online 的逻辑放在这里，pump 只负责读。
        if (slot.lifecycle != BotLifecycle::Online && slot.bot->joined()) {
            slot.lifecycle = BotLifecycle::Online;
            Watchdog::onRecovered(slot.restarts);
        }

        if (slot.lifecycle == BotLifecycle::Connecting
            && now - slot.connectingSince > config_.watchdogTimeout) {
            fail(slot, now);  // 进不了 Play 也算失联，交给看门狗退避重试
            return;
        }
    }

    void Runtime::serviceRestarts(clock::time_point now) {
        for (auto& slot : slots_) {
            if (slot->lifecycle != BotLifecycle::Restarting) continue;
            if (now < slot->nextRestartAt) continue;

            (void)connect(*slot);
        }
    }

    BotSnapshot Runtime::snapshotOf(const Slot& slot) const {
        BotSnapshot out{};

        out.id             = slot.id;
        out.username       = slot.config.username;
        out.lifecycle      = slot.lifecycle;
        out.restarts       = slot.restarts;
        out.restartPending = slot.lifecycle == BotLifecycle::Restarting;

        // 已停止/待重连时没有 Bot 实例，只报生命周期，坐标等保持默认值。
        if (!slot.bot) return out;

        out.joined    = slot.bot->joined();
        out.phase     = slot.bot->phase();
        out.failure   = slot.bot->failure();
        out.dimension = std::string{slot.bot->dimensionType()};

        const auto position = slot.bot->position();
        out.x               = position.x;
        out.y               = position.y;
        out.z               = position.z;

        const auto& player = slot.bot->player();
        out.health         = player.health;
        out.food           = player.food;

        out.chunks       = slot.bot->chunks();
        out.failedChunks = slot.bot->failedChunks();

        return out;
    }

}  // namespace minelink::runtime
