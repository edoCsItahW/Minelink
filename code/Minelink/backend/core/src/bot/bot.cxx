// Copyright (c) 2026. All rights reserved.
// This source code is licensed under the CC BY-NC-SA
// (Creative Commons Attribution-NonCommercial-NoDerivatives) License, By Xiao Songtao.
// This software is protected by copyright law. Reproduction, distribution, or use for commercial
// purposes is prohibited without the author's permission. If you have any questions or require
// permission, please contact the author: edocsitahw@qq.com

/**
 * @file bot.cxx
 * @author edocsitahw
 * @version 1.1
 * @date 2026/11/29 15:22
 * @brief
 * @copyright CC BY-NC-SA 2026. All rights reserved.
 * */
module bot;

import std;
import protocol;

namespace minelink::bot {

    namespace {

        inline constexpr auto step_interval = std::chrono::milliseconds{50};

        inline constexpr double step_seconds = 0.05;

        inline constexpr double gravity           = 0.08;
        inline constexpr double jump_velocity     = 0.42;
        inline constexpr double terminal_velocity = -3.92;

        inline constexpr double reach = 4.5;

        [[nodiscard]] protocol::LoginOptions makeOptions(const BotConfig& config) {
            return protocol::LoginOptions{
                .host            = config.host,
                .port            = config.port,
                .username        = config.username,
                .protocol        = config.protocol,
                .viewDistance    = config.viewDistance,
                .readBufferBytes = 4u * 1024u * 1024u,
                .dumpPackets     = config.dumpPackets,
            };
        }

        [[nodiscard]] bool passableName(std::string_view name) noexcept {
            static constexpr std::string_view exact[] = {
                "air",
                "cave_air",
                "void_air",
                "water",
                "lava",
                "bubble_column",
                "short_grass",
                "grass",
                "tall_grass",
                "fern",
                "large_fern",
                "dead_bush",
                "vine",
                "ladder",
                "torch",
                "wall_torch",
                "soul_torch",
                "soul_wall_torch",
                "redstone_torch",
                "redstone_wall_torch",
                "rail",
                "powered_rail",
                "detector_rail",
                "activator_rail",
                "sugar_cane",
                "wheat",
                "carrots",
                "potatoes",
                "beetroots",
                "lily_pad",
                "seagrass",
                "tall_seagrass",
                "kelp",
                "kelp_plant",
                "nether_sprouts",
                "crimson_roots",
                "warped_roots",
                "hanging_roots",
                "snow",
                "tripwire",
            };

            if (std::ranges::find(exact, name) != std::end(exact)) return true;

            static constexpr std::string_view suffixes[] = {
                "_sapling",        "_flower", "_tulip",   "_carpet", "_button",
                "_pressure_plate", "_sign",   "_banner",  "_torch",  "_rail",
                "_coral",          "_roots",  "_sprouts", "_grass",  "_fern",
            };

            for (auto suffix : suffixes)
                if (name.ends_with(suffix)) return true;

            return false;
        }

        [[nodiscard]] std::chrono::milliseconds digDurationFor(std::string_view name) noexcept {
            using namespace std::chrono_literals;

            if (name == "air" || name == "cave_air" || name == "void_air") return 0ms;

            if (name == "dirt" || name == "grass_block" || name == "sand" || name == "gravel"
                || name == "clay" || name == "soul_sand" || name == "soul_soil"
                || name == "farmland" || name == "dirt_path")
                return 800ms;

            if (name.ends_with("_leaves") || name.ends_with("_sapling") || name.ends_with("_flower")
                || name.ends_with("_tulip") || name == "short_grass" || name == "tall_grass"
                || name == "fern" || name == "dead_bush" || name == "torch")
                return 350ms;

            if (name.ends_with("_log") || name.ends_with("_wood") || name.ends_with("_planks")
                || name.ends_with("_fence") || name.ends_with("_door") || name == "crafting_table"
                || name == "chest" || name == "bookshelf")
                return 3000ms;

            if (name == "stone" || name == "cobblestone" || name == "deepslate"
                || name == "cobbled_deepslate" || name == "andesite" || name == "granite"
                || name == "diorite" || name.ends_with("_ore") || name.ends_with("_stone"))
                return 7500ms;

            return 1500ms;
        }

    }  // namespace

    Bot::Bot(std::unique_ptr<net::IConnection> connection, const BotConfig& config)
        : connection_(std::move(connection))
        , session_(*connection_, makeOptions(config))
        , config_(config) {
        wire();
    }

    Bot::~Bot() = default;

    std::unique_ptr<Bot> Bot::open(const BotConfig& config) {
        auto connection =
            net::connectTcp({config.host, config.port}, config.connectTimeout, config.ioTimeout);

        if (!connection) return nullptr;

        return std::unique_ptr<Bot>{
            new Bot{std::move(*connection), config}
        };
    }

    void Bot::wire() {
        session_.setEventHandler([this](protocol::SessionEvent event) { onEvent(event); });

        session_.setPacketHandler([this](std::int32_t rawId, std::span<const std::byte> body) {
            onPacket(rawId, body);
        });
    }

    void Bot::onPacket(std::int32_t rawId, std::span<const std::byte> body) {
        // config 阶段也会 forward（如 registry_data 0x05），和 play 的 0x05 撞 ID；
        // 世界包只在 Play 阶段有意义。
        if (session_.phase() != protocol::SessionPhase::Play) return;

        const auto id = protocol::v1_20_4::asId<protocol::v1_20_4::play_s2c>(rawId);
        if (!id) return;

        switch (*id) {
            case protocol::v1_20_4::play_s2c::map_chunk: (void)world_.applyChunk(body); break;

            case protocol::v1_20_4::play_s2c::block_change:
                (void)world_.applyBlockChange(body);
                break;

            case protocol::v1_20_4::play_s2c::multi_block_change:
                (void)world_.applyMultiBlockChange(body);
                break;

            case protocol::v1_20_4::play_s2c::update_light: (void)world_.applyLight(body); break;

            default: break;
        }
    }

    void Bot::onEvent(protocol::SessionEvent event) {
        if (event == protocol::SessionEvent::Joined) {
            joined_        = true;
            hasTarget_     = false;
            hasPrediction_ = false;
            world_.setDimension(world::dimensionFor(session_.dimensionType()));
        } else if (event == protocol::SessionEvent::Disconnected) {
            joined_    = false;
            hasTarget_ = false;
        }

        if (event == protocol::SessionEvent::Joined)
            if (eventHandler_) eventHandler_(BotEvent::Joined);

        if (event == protocol::SessionEvent::Disconnected)
            if (eventHandler_) eventHandler_(BotEvent::Disconnected);
    }

    bool Bot::start() { return session_.start(); }

    bool Bot::pump() {
        if (!session_.pump()) return false;

        syncFromServer();

        return true;
    }

    bool Bot::tick() {
        if (!pump()) return false;

        return advance(std::chrono::steady_clock::now());
    }

    bool Bot::advance(std::chrono::steady_clock::time_point now) {
        if (!session_.checkAlive(now)) return false;

        if (now - lastStep_ >= step_interval) {
            lastStep_ = now;
            step();
        }

        evictIfDue();

        return true;
    }

    std::intptr_t Bot::nativeHandle() const noexcept { return connection_->nativeHandle(); }

    void Bot::shutdownSend() noexcept { connection_->shutdownSend(); }

    void Bot::syncFromServer() {
        const auto& player = session_.player();
        if (!player.hasPosition) return;

        const bool changed = !hasPrediction_ || player.x != lastServerX_ || player.y != lastServerY_
                          || player.z != lastServerZ_;

        if (!changed) return;

        position_      = Vec3{player.x, player.y, player.z};
        velocity_      = Vec3{};
        onGround_      = true;
        yaw_           = player.yaw;
        pitch_         = player.pitch;
        lastServerX_   = player.x;
        lastServerY_   = player.y;
        lastServerZ_   = player.z;
        hasPrediction_ = true;
    }

    void Bot::step() {
        if (!joined_ || !hasPrediction_) return;

        bool moved = false;

        if (hasTarget_) {
            const double dx   = target_.x - position_.x;
            const double dz   = target_.z - position_.z;
            const double dist = std::hypot(dx, dz);
            const double dy   = target_.y - position_.y;

            if (dist < 0.35 && std::abs(dy) < 0.75) {
                hasTarget_ = false;
            } else {
                yaw_   = wrapYaw(yawTo(dx, dz));
                pitch_ = 0.0f;

                const double stepLength = std::min(speed_ * step_seconds, dist);

                bool okX = true;
                bool okZ = true;

                if (dist > 1e-9) {
                    okX = tryMove(stepLength * dx / dist, 0.0);
                    okZ = tryMove(0.0, stepLength * dz / dist);
                }

                moved = true;

                // 水平被挡：只要能抬起 1 格就跳（覆盖 1 格台阶/栅栏）。
                if ((!okX || !okZ) && onGround_) {
                    Vec3 raised = position_;
                    raised.y += 1.0;

                    if (!collides(raised)) {
                        velocity_.y = jump_velocity;
                        onGround_   = false;
                    }
                } else if (onGround_ && dy > 0.5 && dist < 1.5) {
                    Vec3 raised = position_;
                    raised.y += 1.0;

                    if (!collides(raised)) {
                        velocity_.y = jump_velocity;
                        onGround_   = false;
                    }
                }
            }
        }

        if (!onGround_) {
            velocity_.y -= gravity;
            if (velocity_.y < terminal_velocity) velocity_.y = terminal_velocity;

            Vec3 next = position_;
            next.y += velocity_.y;

            if (collides(next)) {
                if (velocity_.y < 0.0) {
                    // 落地：向下吸附到最近的可站立高度，避免在 0.05 的缝里抖。
                    Vec3 probe = position_;
                    for (int i = 0; i < 100; ++i) {
                        Vec3 below = probe;
                        below.y -= 0.05;
                        if (collides(below)) break;
                        probe = below;
                    }
                    position_ = probe;
                    onGround_ = true;
                }
                velocity_.y = 0.0;
            } else {
                position_ = next;
            }

            moved = true;
        } else {
            Vec3 below = position_;
            below.y -= 0.05;

            if (!collides(below)) {
                onGround_   = false;
                velocity_.y = 0.0;
                moved       = true;
            }
        }

        if (moved) sendPositionLook();
    }

    bool Bot::tryMove(double dx, double dz) {
        if (dx == 0.0 && dz == 0.0) return true;

        Vec3 next = position_;
        next.x += dx;
        next.z += dz;

        // 不往未加载的 chunk 里走：那里按空气处理会直接掉下去。
        if (!world_.hasChunk(chunkCoord(next.x), chunkCoord(next.z))) return false;

        if (collides(next)) return false;

        position_ = next;
        return true;
    }

    bool Bot::collides(const Vec3& feet) const {
        const Aabb box = playerAabb(feet);

        const auto minX = static_cast<std::int32_t>(std::floor(box.minX));
        const auto maxX = static_cast<std::int32_t>(std::floor(box.maxX - 1e-9));
        const auto minY = static_cast<std::int32_t>(std::floor(box.minY));
        const auto maxY = static_cast<std::int32_t>(std::floor(box.maxY - 1e-9));
        const auto minZ = static_cast<std::int32_t>(std::floor(box.minZ));
        const auto maxZ = static_cast<std::int32_t>(std::floor(box.maxZ - 1e-9));

        for (std::int32_t x = minX; x <= maxX; ++x)
            for (std::int32_t y = minY; y <= maxY; ++y)
                for (std::int32_t z = minZ; z <= maxZ; ++z)
                    if (!passable(x, y, z)) return true;

        return false;
    }

    bool Bot::passable(std::int32_t x, std::int32_t y, std::int32_t z) const {
        if (!world_.hasChunk(chunkCoord(x), chunkCoord(z))) return true;  // 未加载按空气
        if (world_.blockState(x, y, z) == 0) return true;

        return passableName(world_.blockName(x, y, z));
    }

    bool Bot::withinReach(BlockPos target) const {
        if (!hasPrediction_) return false;

        const double dx = static_cast<double>(target.x) + 0.5 - position_.x;
        const double dy = static_cast<double>(target.y) + 0.5 - (position_.y + eye_height);
        const double dz = static_cast<double>(target.z) + 0.5 - position_.z;

        return dx * dx + dy * dy + dz * dz <= reach * reach;
    }

    void Bot::sendPositionLook() {
        const auto packet = protocol::v1_20_4::c2s::position_look{
            .x         = position_.x,
            .y         = position_.y,
            .z         = position_.z,
            .yaw       = yaw_,
            .pitch     = pitch_,
            .on_ground = static_cast<std::uint8_t>(onGround_ ? 0x01 : 0x00),
        };

        std::array<std::byte, 64> buffer{};
        const auto size = protocol::encodePacket(packet, buffer);

        if (size == 0) return;

        (void)session_.send(
            protocol::v1_20_4::play_c2s::position_look,
            std::span<const std::byte>{buffer.data(), size}
        );
    }

    bool Bot::sendLookPacket(float yaw, float pitch) {
        const auto packet =
            protocol::v1_20_4::c2s::look{.yaw = yaw, .pitch = pitch, .on_ground = onGround_};

        std::array<std::byte, 16> buffer{};
        const auto size = protocol::encodePacket(packet, buffer);

        if (size == 0) return false;

        return session_.send(
            protocol::v1_20_4::play_c2s::look, std::span<const std::byte>{buffer.data(), size}
        );
    }

    bool Bot::sendDigPacket(
        std::int32_t status, BlockPos target, std::int8_t face, std::int32_t sequence
    ) {
        const auto packet = protocol::v1_20_4::c2s::block_dig{
            .status   = status,
            .position = packBlockPos(target.x, target.y, target.z),
            .face     = static_cast<std::uint8_t>(face),
            .sequence = sequence,
        };

        std::array<std::byte, 32> buffer{};
        const auto size = protocol::encodePacket(packet, buffer);

        if (size == 0) return false;

        return session_.send(
            protocol::v1_20_4::play_c2s::block_dig, std::span<const std::byte>{buffer.data(), size}
        );
    }

    bool Bot::sendPlacePacket(BlockPos support, std::int8_t face, std::int32_t sequence) {
        const auto packet = protocol::v1_20_4::c2s::block_place{
            .hand         = 0,
            .position     = packBlockPos(support.x, support.y, support.z),
            .face         = static_cast<std::int32_t>(face),
            .cursor_x     = 0.5f,
            .cursor_y     = 0.5f,
            .cursor_z     = 0.5f,
            .inside_block = false,
            .sequence     = sequence,
        };

        std::array<std::byte, 48> buffer{};
        const auto size = protocol::encodePacket(packet, buffer);

        if (size == 0) return false;

        return session_.send(
            protocol::v1_20_4::play_c2s::block_place,
            std::span<const std::byte>{buffer.data(), size}
        );
    }

    bool Bot::sendHotbarPacket(std::int32_t slot) {
        const auto packet =
            protocol::v1_20_4::c2s::held_item_slot{.slot = static_cast<std::uint16_t>(slot)};

        std::array<std::byte, 8> buffer{};
        const auto size = protocol::encodePacket(packet, buffer);

        if (size == 0) return false;

        return session_.send(
            protocol::v1_20_4::play_c2s::held_item_slot,
            std::span<const std::byte>{buffer.data(), size}
        );
    }

    bool Bot::waitFor(protocol::SessionPhase target, std::chrono::seconds limit) {
        const auto deadline = std::chrono::steady_clock::now() + limit;

        while (std::chrono::steady_clock::now() < deadline) {
            if (!pump()) return false;
            if (session_.phase() == target) return true;
            if (session_.phase() == protocol::SessionPhase::Closed) return false;
        }

        return session_.phase() == target;
    }

    bool Bot::waitForJoined(std::chrono::seconds limit) {
        if (joined_) return true;

        const auto deadline = std::chrono::steady_clock::now() + limit;

        while (std::chrono::steady_clock::now() < deadline) {
            if (!pump()) return false;
            if (joined_) return true;
            if (session_.phase() == protocol::SessionPhase::Closed) return false;
        }

        return joined_;
    }

    bool Bot::waitForChunk(std::int32_t chunkX, std::int32_t chunkZ, std::chrono::seconds limit) {
        const auto deadline = std::chrono::steady_clock::now() + limit;

        while (std::chrono::steady_clock::now() < deadline) {
            if (world_.hasChunk(chunkX, chunkZ)) return true;
            if (!pump()) return false;
        }

        return world_.hasChunk(chunkX, chunkZ);
    }

    bool Bot::waitForChunks(std::int32_t radius, std::chrono::seconds limit) {
        if (!ensurePosition(std::min(limit, std::chrono::seconds{5}))) return false;

        const auto deadline = std::chrono::steady_clock::now() + limit;

        while (std::chrono::steady_clock::now() < deadline) {
            const auto centerX = chunkCoord(session_.player().x);
            const auto centerZ = chunkCoord(session_.player().z);

            bool ready = true;

            for (std::int32_t dx = -radius; dx <= radius && ready; ++dx)
                for (std::int32_t dz = -radius; dz <= radius && ready; ++dz)
                    if (!world_.hasChunk(centerX + dx, centerZ + dz)) ready = false;

            if (ready) return true;
            if (!pump()) return false;
        }

        return false;
    }

    bool Bot::say(std::string_view text) { return session_.say(text); }

    bool Bot::look(float yaw, float pitch) {
        if (!joined_) return false;

        yaw_   = wrapYaw(yaw);
        pitch_ = clampPitch(pitch);

        return sendLookPacket(yaw_, pitch_);
    }

    bool Bot::lookAt(BlockPos target) {
        return lookAt(
            static_cast<double>(target.x) + 0.5, static_cast<double>(target.y) + 0.5,
            static_cast<double>(target.z) + 0.5
        );
    }

    bool Bot::lookAt(double x, double y, double z) {
        if (!ensurePosition(std::chrono::seconds{2})) return false;

        const double dx = x - position_.x;
        const double dy = y - (position_.y + eye_height);
        const double dz = z - position_.z;

        return look(yawTo(dx, dz), pitchTo(dy, std::hypot(dx, dz)));
    }

    bool Bot::gotoBlock(BlockPos target, std::chrono::seconds timeout, double speed) {
        if (!joined_ || !ensurePosition(std::chrono::seconds{5})) return false;

        if (!ensureChunk(target.x, target.z, std::chrono::seconds{5})) return false;

        stopMoving();

        target_ = Vec3{
            static_cast<double>(target.x) + 0.5, static_cast<double>(target.y) + 1.0,
            static_cast<double>(target.z) + 0.5
        };
        hasTarget_ = true;
        speed_     = std::clamp(speed, 1.0, 8.0);

        const auto deadline = std::chrono::steady_clock::now() + timeout;

        while (std::chrono::steady_clock::now() < deadline) {
            if (!tick()) {
                stopMoving();
                return false;
            }

            if (!hasTarget_) return true;
        }

        stopMoving();
        return false;
    }

    bool Bot::gotoXZ(std::int32_t x, std::int32_t z, std::chrono::seconds timeout, double speed) {
        if (!joined_ || !ensurePosition(std::chrono::seconds{5})) return false;

        if (!ensureChunk(x, z, std::chrono::seconds{5})) return false;

        const auto surface = world_.heightmap(world::HeightmapKind::WorldSurface, x, z);

        const auto standY = surface >= world_.dimension().minY
                              ? surface
                              : static_cast<std::int32_t>(std::floor(position_.y)) - 1;

        return gotoBlock(BlockPos{x, standY, z}, timeout, speed);
    }

    void Bot::stopMoving() noexcept { hasTarget_ = false; }

    bool Bot::moving() const noexcept { return hasTarget_; }

    bool Bot::dig(BlockPos target, std::int8_t face, std::chrono::milliseconds timeout) {
        if (!joined_ || !ensurePosition(std::chrono::seconds{5})) return false;

        stopMoving();

        if (!ensureChunk(target.x, target.z, std::chrono::seconds{5})) return false;

        if (!withinReach(target)) return false;
        if (!world_.hasChunk(chunkCoord(target.x), chunkCoord(target.z))) return false;

        const auto before = world_.blockState(target.x, target.y, target.z);
        if (before == 0) return true;  // 已经是空气

        (void)lookAt(target);

        if (!sendDigPacket(0, target, face, ++actionSequence_)) return false;

        idle(digDurationFor(world_.blockName(target.x, target.y, target.z)));

        if (!sendDigPacket(2, target, face, ++actionSequence_)) return false;

        const auto deadline = std::chrono::steady_clock::now() + timeout;

        while (std::chrono::steady_clock::now() < deadline) {
            if (!tick()) return false;

            if (world_.blockState(target.x, target.y, target.z) != before) return true;
        }

        return world_.blockState(target.x, target.y, target.z) != before;
    }

    bool Bot::place(BlockPos support, std::int8_t face, std::int32_t hotbarSlot) {
        if (!joined_ || !ensurePosition(std::chrono::seconds{5})) return false;

        if (hotbarSlot >= 0 && !selectHotbar(hotbarSlot)) return false;
        if (!withinReach(support)) return false;

        (void)lookAt(support);

        if (!sendPlacePacket(support, face, ++actionSequence_)) return false;

        idle(std::chrono::milliseconds{100});

        return true;
    }

    bool Bot::selectHotbar(std::int32_t slot) {
        if (!joined_ || slot < 0 || slot > 8) return false;

        return sendHotbarPacket(slot);
    }

    bool Bot::jump() {
        if (!joined_ || !ensurePosition(std::chrono::seconds{2})) return false;
        if (!onGround_) return false;

        velocity_.y = jump_velocity;
        onGround_   = false;

        return true;
    }

    void Bot::idle(std::chrono::milliseconds duration) {
        const auto deadline = std::chrono::steady_clock::now() + duration;

        while (std::chrono::steady_clock::now() < deadline)
            if (!tick()) return;
    }

    bool Bot::ensureChunk(std::int32_t blockX, std::int32_t blockZ, std::chrono::seconds limit) {
        return waitForChunk(
            chunkCoord(static_cast<double>(blockX)), chunkCoord(static_cast<double>(blockZ)), limit
        );
    }

    bool Bot::ensurePosition(std::chrono::seconds limit) {
        if (hasPrediction_) return true;

        const auto deadline = std::chrono::steady_clock::now() + limit;

        while (std::chrono::steady_clock::now() < deadline) {
            if (!pump()) return false;
            if (hasPrediction_) return true;
            if (session_.phase() == protocol::SessionPhase::Closed) return false;
        }

        return hasPrediction_;
    }

    void Bot::evictIfDue() {
        if (!session_.player().hasPosition) return;

        const auto now = std::chrono::steady_clock::now();
        if (now - lastEvict_ < std::chrono::seconds{2}) return;

        lastEvict_ = now;

        (void)world_.evictOutside(
            chunkCoord(position_.x), chunkCoord(position_.z), config_.viewDistance + 1
        );
    }

    std::int32_t Bot::chunkCoord(double value) noexcept {
        return static_cast<std::int32_t>(
            std::floor(value / static_cast<double>(world::section_size))
        );
    }

    bool Bot::joined() const noexcept { return joined_; }

    bool Bot::hasPosition() const noexcept { return session_.player().hasPosition; }

    Vec3 Bot::position() const noexcept {
        if (!hasPrediction_)
            return Vec3{session_.player().x, session_.player().y, session_.player().z};

        return position_;
    }

    BlockPos Bot::blockPosition() const noexcept {
        const auto pos = position();

        return BlockPos{
            static_cast<std::int32_t>(std::floor(pos.x)),
            static_cast<std::int32_t>(std::floor(pos.y)),
            static_cast<std::int32_t>(std::floor(pos.z)),
        };
    }

    const protocol::PlayerState& Bot::player() const noexcept { return session_.player(); }

    protocol::SessionPhase Bot::phase() const noexcept { return session_.phase(); }

    protocol::SessionFailure Bot::failure() const noexcept { return session_.failure(); }

    std::string_view Bot::dimensionType() const noexcept { return session_.dimensionType(); }

    std::size_t Bot::chunks() const noexcept { return world_.chunkCount(); }

    std::size_t Bot::failedChunks() const noexcept { return world_.failedChunks(); }

    void Bot::setEventHandler(EventHandler handler) { eventHandler_ = std::move(handler); }

}  // namespace minelink::bot
