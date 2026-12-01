// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file bot.decl.ixx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/29 15:16
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
export module bot:bot.decl;

import std;
import net;
import world;
import protocol;
import :movement;

export namespace minelink::bot {

    struct BlockPos {
        std::int32_t x{};
        std::int32_t y{};
        std::int32_t z{};

        [[nodiscard]] friend constexpr bool operator==(const BlockPos&, const BlockPos&) noexcept =
            default;
    };

    struct BotConfig {
        std::string host{"127.0.0.1"};
        std::uint16_t port{25565};
        std::string username{"MineLinkBot"};
        std::int32_t protocol{765};
        std::uint8_t viewDistance{8};

        std::chrono::milliseconds connectTimeout{5000};

        std::chrono::milliseconds ioTimeout{20};

        bool dumpPackets{false};
    };

    enum class BotEvent : std::uint8_t { Joined, Disconnected };

    using EventHandler = std::function<void(BotEvent)>;

    /**
     * @if zh
     * @brief 一个机器人
     * @details 一个机器人：连接 + LoginSession + WorldModel + 动作
     * @warning 非线程安全：所有调用必须在同一个线程（CLI主循环）里
     * @code{.cpp}
     * BotConfig cfg{.host = "127.0.0.1", .username = "BotA"};
     * auto bot = Bot::open(cfg);
     * if (!bot || !bot->start() || !bot->waitForJoined(15s)) return 1;
     * bot->gotoBlock({100, 64, 200}, 30s);
     * bot->say("hello");
     * @endcode
     * @endif
     */
    class Bot {
    public:
        [[nodiscard]] static std::unique_ptr<Bot> open(const BotConfig& config);

        ~Bot();

        Bot(const Bot&)            = delete;
        Bot& operator=(const Bot&) = delete;

        [[nodiscard]] bool start();

        [[nodiscard]] bool pump();

        [[nodiscard]] bool tick();

        [[nodiscard]] bool advance(std::chrono::steady_clock::time_point now);

        [[nodiscard]] std::intptr_t nativeHandle() const noexcept;

        void shutdownSend() noexcept;

        [[nodiscard]] bool waitFor(protocol::SessionPhase target, std::chrono::seconds limit);

        [[nodiscard]] bool waitForJoined(std::chrono::seconds limit);

        [[nodiscard]] bool waitForChunk(
            std::int32_t chunkX, std::int32_t chunkZ, std::chrono::seconds limit
        );

        [[nodiscard]] bool waitForChunks(std::int32_t radius, std::chrono::seconds limit);

        [[nodiscard]] bool say(std::string_view text);

        [[nodiscard]] bool look(float yaw, float pitch);

        [[nodiscard]] bool lookAt(BlockPos target);

        [[nodiscard]] bool lookAt(double x, double y, double z);

        [[nodiscard]] bool gotoBlock(
            BlockPos target, std::chrono::seconds timeout = std::chrono::seconds{30},
            double speed = 4.3
        );

        [[nodiscard]] bool gotoXZ(
            std::int32_t x, std::int32_t z, std::chrono::seconds timeout = std::chrono::seconds{30},
            double speed = 4.3
        );

        void stopMoving() noexcept;

        [[nodiscard]] bool moving() const noexcept;

        [[nodiscard]] bool dig(
            BlockPos target, std::int8_t face = 1,
            std::chrono::milliseconds timeout = std::chrono::milliseconds{12000}
        );

        [[nodiscard]] bool place(
            BlockPos support, std::int8_t face = 1, std::int32_t hotbarSlot = -1
        );

        [[nodiscard]] bool selectHotbar(std::int32_t slot);

        [[nodiscard]] bool jump();

        [[nodiscard]] bool joined() const noexcept;

        [[nodiscard]] bool hasPosition() const noexcept;

        [[nodiscard]] Vec3 position() const noexcept;

        [[nodiscard]] BlockPos blockPosition() const noexcept;

        [[nodiscard]] const protocol::PlayerState& player() const noexcept;

        [[nodiscard]] protocol::SessionPhase phase() const noexcept;

        [[nodiscard]] protocol::SessionFailure failure() const noexcept;

        [[nodiscard]] std::string_view dimensionType() const noexcept;

        template<typename Self>
        [[nodiscard]] auto& world(this Self& self) noexcept;

        template<typename Self>
        [[nodiscard]] auto& session(this Self& self) noexcept;

        [[nodiscard]] std::size_t chunks() const noexcept;

        [[nodiscard]] std::size_t failedChunks() const noexcept;

        void setEventHandler(EventHandler handler);

    private:
        Bot(std::unique_ptr<net::IConnection> connection, const BotConfig& config);

        void wire();

        void onPacket(std::int32_t rawId, std::span<const std::byte> body);

        void onEvent(protocol::SessionEvent event);

        void syncFromServer();

        void step();

        [[nodiscard]] bool tryMove(double dx, double dz);

        [[nodiscard]] bool collides(const Vec3& feet) const;

        [[nodiscard]] bool passable(std::int32_t x, std::int32_t y, std::int32_t z) const;

        [[nodiscard]] bool withinReach(BlockPos target) const;

        void sendPositionLook();

        [[nodiscard]] bool sendLookPacket(float yaw, float pitch);

        [[nodiscard]] bool sendDigPacket(
            std::int32_t status, BlockPos target, std::int8_t face, std::int32_t sequence
        );

        [[nodiscard]] bool sendPlacePacket(
            BlockPos support, std::int8_t face, std::int32_t sequence
        );

        [[nodiscard]] bool sendHotbarPacket(std::int32_t slot);

        void idle(std::chrono::milliseconds duration);

        void evictIfDue();

        [[nodiscard]] bool ensureChunk(
            std::int32_t blockX, std::int32_t blockZ, std::chrono::seconds limit
        );

        [[nodiscard]] bool ensurePosition(std::chrono::seconds limit);

        [[nodiscard]] static std::int32_t chunkCoord(double value) noexcept;

        std::unique_ptr<net::IConnection> connection_;
        protocol::LoginSession session_;
        world::WorldModel world_;
        BotConfig config_;
        EventHandler eventHandler_;

        bool joined_{false};
        bool hasPrediction_{false};
        bool onGround_{true};
        Vec3 position_{};
        Vec3 velocity_{};
        float yaw_{};
        float pitch_{};
        double lastServerX_{};
        double lastServerY_{};
        double lastServerZ_{};

        bool hasTarget_{false};
        Vec3 target_{};
        double speed_{4.3};

        std::int32_t actionSequence_{0};
        std::chrono::steady_clock::time_point lastStep_{};
        std::chrono::steady_clock::time_point lastEvict_{};
    };

}  // namespace minelink::bot
