// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file runtime.ixx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/30 21:25
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module runtime:runtime;

import std;
import bot;
import protocol;

export namespace minelink::runtime {

    using BotId = std::uint32_t;

    enum class BotLifecycle : std::uint8_t {
        Created,
        Connecting,
        Online,
        Restarting,
        Stopped,
        Failed,
    };

    enum class SpawnError : std::uint8_t {
        TooManyBots,
        ConnectFailed,
    };

    struct RuntimeConfig {
        std::chrono::milliseconds tickInterval{50};

        std::chrono::milliseconds ioWaitBudget{10};

        std::chrono::milliseconds watchdogTimeout{30'000};

        std::chrono::milliseconds restartBackoff{2'000};

        std::uint32_t maxRestarts{3};

        std::size_t maxBots{128};
    };

    struct BotSnapshot {
        BotId id{};
        std::string username;
        BotLifecycle lifecycle{BotLifecycle::Created};

        bool joined{false};
        protocol::SessionPhase phase{protocol::SessionPhase::Idle};
        protocol::SessionFailure failure{protocol::SessionFailure::None};
        std::string dimension;

        double x{};
        double y{};
        double z{};
        std::int32_t health{};
        std::int32_t food{};

        std::size_t chunks{};
        std::size_t failedChunks{};

        std::uint32_t restarts{};
        bool restartPending{false};
    };

    class Watchdog {
    public:
        explicit Watchdog(
            std::uint32_t maxRestarts             = 3,
            std::chrono::milliseconds baseBackoff = std::chrono::milliseconds{2000}
        ) noexcept;

        [[nodiscard]] std::optional<std::chrono::milliseconds> onFailure(
            std::uint32_t& restarts
        ) const noexcept;

        static void onRecovered(std::uint32_t& restarts) noexcept;

        [[nodiscard]] std::uint32_t maxRestarts() const noexcept;

    private:
        std::uint32_t maxRestarts_;
        std::chrono::milliseconds baseBackoff_;
    };

    class Runtime {
    public:
        explicit Runtime(RuntimeConfig config = {});
        ~Runtime();

        Runtime(const Runtime&)            = delete;
        Runtime& operator=(const Runtime&) = delete;

        [[nodiscard]] std::expected<BotId, SpawnError> spawn(bot::BotConfig config);

        [[nodiscard]] bool start(BotId id);

        [[nodiscard]] bool stop(BotId id);

        void stopAll();

        [[nodiscard]] std::optional<BotSnapshot> snapshot(BotId id) const;

        [[nodiscard]] std::vector<BotSnapshot> snapshots() const;

        [[nodiscard]] std::size_t active() const noexcept;

        void pollOnce();

        void run(std::chrono::milliseconds duration);

        [[nodiscard]] const RuntimeConfig& config() const noexcept;

        [[nodiscard]] std::uint64_t ticks() const noexcept;

        [[nodiscard]] std::chrono::milliseconds lastTickCost() const noexcept;

    private:
        struct Slot;

        [[nodiscard]] Slot* find(BotId id) noexcept;
        [[nodiscard]] const Slot* find(BotId id) const noexcept;

        [[nodiscard]] bool connect(Slot& slot);

        void fail(Slot& slot, std::chrono::steady_clock::time_point now);

        void pumpReadable(std::chrono::milliseconds waitBudget);

        void advanceAll(std::chrono::steady_clock::time_point now);

        void serviceRestarts(std::chrono::steady_clock::time_point now);

        void advanceOne(Slot& slot, std::chrono::steady_clock::time_point now);

        [[nodiscard]] BotSnapshot snapshotOf(const Slot& slot) const;

        RuntimeConfig config_;
        Watchdog watchdog_;

        std::vector<std::unique_ptr<Slot>> slots_;
        std::unordered_map<BotId, std::size_t> index_;

        std::vector<std::intptr_t> handles_;
        std::vector<Slot*> polled_;
        std::vector<std::uint8_t> readable_;

        BotId nextId_{1};
        std::uint64_t ticks_{0};
        std::chrono::milliseconds lastTickCost_{0};
        std::chrono::steady_clock::time_point nextTickAt_{};
    };

}  // namespace minelink::runtime
