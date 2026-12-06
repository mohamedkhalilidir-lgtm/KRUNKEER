#pragma once

#include "data/MockGameFeed.h"
#include "core/Config.h"
#include <chrono>
#include <memory>
#include <string>
#include <vector>

namespace krk::data {

enum class EntityCategory : std::uint8_t { Player, Weapon, Equipment, Medical, Resource, Container, World, Other };
enum class Rarity : std::uint8_t { Common, Uncommon, Rare, Epic, Legendary };

struct PlayerEntity {
    Player player;
    EntityCategory category = EntityCategory::Player;
    float maxHealth = 1.0f;
};
struct LootEntity {
    std::uint32_t id = 0;
    std::string itemName;
    Vec3 position{};
    float distance = 0.0f;
    Rarity rarity = Rarity::Common;
    EntityCategory category = EntityCategory::Other;
    core::Color4 displayColor{};
};
struct WorldEntity {
    std::uint32_t id = 0;
    EntityCategory category = EntityCategory::World;
    Vec3 position{};
    float distance = 0.0f;
    std::string displayLabel;
};

enum class SyntheticScenario : std::uint8_t { SmallGroup, LargeGroup, MixedLoot, DistanceBands, MissingData, Disconnected };

struct ProviderFrame {
    std::vector<Player> players;
    std::vector<LootEntity> loot;
    std::vector<WorldEntity> world;
    std::uint32_t frame = 0;
    Vec2 viewport{};
};

class IDataProvider {
public:
    virtual ~IDataProvider() = default;
    virtual const char* name() const noexcept = 0;
    virtual bool start() noexcept = 0;
    virtual void stop() noexcept = 0;
    virtual bool acquire(float dtSeconds, Vec2 viewport, ProviderFrame& out,
                         std::string& error) noexcept = 0;
    virtual void setScenario(SyntheticScenario) noexcept {}
};

struct LoaderStatus {
    std::string provider = "Synthetic simulator";
    std::string error;
    std::size_t records = 0;
    std::size_t playerRecords = 0;
    std::size_t lootRecords = 0;
    std::size_t worldRecords = 0;
    std::size_t validationErrors = 0;
    double updatesPerSecond = 0.0;
    std::chrono::steady_clock::time_point lastUpdate{};
    bool running = false;
};

class DataLoader {
public:
    explicit DataLoader(std::unique_ptr<IDataProvider> provider = {});
    ~DataLoader();
    DataLoader(const DataLoader&) = delete;
    DataLoader& operator=(const DataLoader&) = delete;

    bool start() noexcept;
    void stop() noexcept;
    bool update(float dtSeconds, Vec2 viewport) noexcept;
    const ProviderFrame& frame() const noexcept { return m_frame; }
    const LoaderStatus& status() const noexcept { return m_status; }
    void setScenario(SyntheticScenario scenario) noexcept;
    SyntheticScenario scenario() const noexcept { return m_scenario; }

private:
    static std::size_t validate(const ProviderFrame& frame) noexcept;
    std::unique_ptr<IDataProvider> m_provider;
    ProviderFrame m_frame;
    LoaderStatus m_status;
    std::chrono::steady_clock::time_point m_windowStart{};
    std::size_t m_windowUpdates = 0;
    SyntheticScenario m_scenario = SyntheticScenario::SmallGroup;
};

} // namespace krk::data
