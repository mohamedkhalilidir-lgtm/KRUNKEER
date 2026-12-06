#pragma once
//
// data/MockGameFeed.h
//
// Pure-data stand-in for an external game state source. Generates:
//   - a "local player" at origin
//   - N "remote players" walking around in a circle, with crude bone
//     positions (head, chest, hands, feet) suitable for ESP skeleton
//
// The feed runs entirely on the CPU; no I/O, no memory reads from real
// processes. In a deployment scenario this object would be swapped for
// a back-end that digests a real game's view-model.
//

#include "core/Math.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace krk::data {

using core::Vec2;
using core::Vec3;

struct Bone { Vec3 pos = {}; std::string name; };

struct Player {
    std::uint32_t id        = 0;
    std::string    name;
    bool           isLocal  = false;
    bool           isFriend = false;
    Vec3           origin   = {};
    float          yawRad   = 0.0f;
    float          pitchRad = 0.0f;
    float          health01 = 1.0f;
    bool           visible  = true;
    std::array<Bone, 6> bones{};
    float           distanceFromLocal = 0.0f;
};

class MockGameFeed {
public:
    MockGameFeed() noexcept;
    void reset() noexcept;
    void advance(float dtSeconds) noexcept;

    std::uint32_t frame() const noexcept { return m_frameIdx; }

    const std::vector<Player>& players() const noexcept { return m_players; }
    const Player& localPlayer() const noexcept { return m_players.front(); }

    // For UI panels & overlay math.
    Vec2 viewport() const noexcept { return m_viewport; }
    void setViewport(Vec2 v) noexcept { m_viewport = v; }
    void setSnapshot(const std::vector<Player>& players, std::uint32_t frame, Vec2 viewport) {
        if (players.empty()) return;   // localPlayer() must stay valid
        m_players = players; m_frameIdx = frame; m_viewport = viewport;
    }

    float worldUnitsPerMeter() const noexcept { return 39.37f; } // identity-ish

private:
    std::uint32_t m_frameIdx = 0;
    std::vector<Player> m_players;
    Vec2 m_viewport{};
};

} // namespace krk::data
