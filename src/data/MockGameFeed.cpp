#include "data/MockGameFeed.h"
#include <cstddef>
#include <cmath>
#include <string>

namespace krk::data {

using core::kPi;

namespace {

std::array<Bone, 6> makeBones() {
    return {{
        Bone{ Vec3{ 0.0f,  1.7f, 0.0f }, "head" },
        Bone{ Vec3{ 0.0f,  1.4f, 0.0f }, "chest" },
        Bone{ Vec3{ 0.0f,  1.4f, 0.0f }, "pelvis" },
        Bone{ Vec3{-0.4f,  1.0f, 0.0f }, "larm" },
        Bone{ Vec3{ 0.4f,  1.0f, 0.0f }, "rarm" },
        Bone{ Vec3{ 0.0f, -1.0f, 0.0f }, "feet" },
    }};
}

} // namespace

MockGameFeed::MockGameFeed() noexcept {
    reset(); // populate so localPlayer() never observes an empty vector
}

void MockGameFeed::reset() noexcept {
    m_frameIdx = 0;
    m_players.clear();
    m_players.reserve(16);

    Player local{};
    local.id = 1;
    local.name = "KRUNKER";
    local.isLocal = true;
    local.origin = { 0.0f, 0.0f, 0.0f };
    local.distanceFromLocal = 0.0f;
    local.health01 = 1.0f;
    local.bones = makeBones();
    m_players.push_back(local);

    struct Spec { float radius; float height; bool isFriend; const char* name; };
    std::array<Spec, 10> specs = {{
        { 8.0f, 0.0f, false, "Aria"      },
        {12.0f, 0.5f, false, "Ronan"     },
        {16.0f, 1.0f, true,  "Pixel"     },
        {20.0f, 1.5f, false, "Sable"     },
        {24.0f, 2.0f, true,  "Deci"      },
        {28.0f, 2.5f, false, "Marrow"    },
        {32.0f, 3.0f, false, "Hirsch"    },
        {36.0f, 3.5f, true,  "Larkin"    },
        {40.0f, 4.0f, false, "Tess"      },
        {44.0f, 4.5f, true,  "Brodie"    },
    }};
    for (std::size_t i = 0; i < specs.size(); ++i) {
        Player p{};
        p.id = static_cast<std::uint32_t>(i + 2);
        p.name = specs[i].name;
        p.isFriend = specs[i].isFriend;
        p.origin = { specs[i].radius, specs[i].height, 0.0f };
        p.health01 = 1.0f;
        p.bones = makeBones();
        m_players.push_back(p);
    }
}

void MockGameFeed::advance(float dtSeconds) noexcept {
    m_frameIdx++;
    if (m_players.empty()) reset();

    const float time = static_cast<float>(m_frameIdx) * dtSeconds;
    Player& local = m_players.front();
    // Local stays put; rotate yaw for visualization.
    local.yawRad   = std::sin(time * 0.4f) * 0.4f;
    local.pitchRad = 0.0f;

    for (std::size_t i = 1; i < m_players.size(); ++i) {
        Player& p = m_players[i];
        const float radius = std::hypot(p.origin.x, p.origin.z);
        const float ang    = std::atan2(p.origin.z, p.origin.x) + dtSeconds * (0.4f + 0.04f * i);
        p.origin.x = radius * std::cos(ang);
        p.origin.z = radius * std::sin(ang);
        p.yawRad   = -ang + kPi; // face inward
        // Bone motion: walk cycle.
        float phase = time * (4.0f + 0.4f * static_cast<float>(i));
        float swing = std::sin(phase) * 0.35f;
        p.bones[3].pos.x = -0.4f - 0.20f * swing;
        p.bones[4].pos.x =  0.4f + 0.20f * swing;
        p.bones[5].pos.x = swing;
        p.distanceFromLocal = std::hypot(p.origin.x, p.origin.y, p.origin.z);
    }
    local.distanceFromLocal = 0.0f;
}

} // namespace krk::data
