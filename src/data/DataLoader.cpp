#include "data/DataLoader.h"

#include <cmath>
#include <limits>

namespace krk::data {
namespace {

class SyntheticProvider final : public IDataProvider {
public:
    const char* name() const noexcept override { return "Synthetic simulator"; }
    bool start() noexcept override { m_feed.reset(); return true; }
    void stop() noexcept override {}
    void setScenario(SyntheticScenario scenario) noexcept override { m_scenario = scenario; }
    bool acquire(float dt, Vec2 viewport, ProviderFrame& out, std::string&) noexcept override {
        if (m_scenario == SyntheticScenario::Disconnected) return false;
        m_feed.setViewport(viewport);
        m_feed.advance(dt);
        out.players = m_feed.players();
        if (m_scenario == SyntheticScenario::SmallGroup && out.players.size() > 5) out.players.resize(5);
        if (m_scenario == SyntheticScenario::LargeGroup) {
            const auto seed = out.players;
            for (int batch = 1; batch <= 4; ++batch) for (std::size_t i = 1; i < seed.size(); ++i) {
                auto copy = seed[i]; copy.id += static_cast<std::uint32_t>(batch * 100);
                copy.name += " " + std::to_string(batch + 1);
                copy.origin.x += batch * 12.0f; copy.distanceFromLocal = std::hypot(copy.origin.x, copy.origin.y, copy.origin.z);
                out.players.push_back(std::move(copy));
            }
        }
        if (m_scenario == SyntheticScenario::DistanceBands) {
            for (std::size_t i = 1; i < out.players.size(); ++i) {
                out.players[i].origin.x = 10.0f + static_cast<float>(i) * 35.0f;
                out.players[i].origin.z = 0.0f;
                out.players[i].distanceFromLocal = std::abs(out.players[i].origin.x);
            }
        }
        out.loot.clear();
        if (m_scenario == SyntheticScenario::MixedLoot) {
            static constexpr const char* names[] = { "Field rifle", "Armor vest", "Medkit", "Scrap bundle", "Supply crate", "Unknown item" };
            static constexpr EntityCategory categories[] = { EntityCategory::Weapon, EntityCategory::Equipment, EntityCategory::Medical, EntityCategory::Resource, EntityCategory::Container, EntityCategory::Other };
            static constexpr Rarity rarities[] = { Rarity::Rare, Rarity::Uncommon, Rarity::Common, Rarity::Common, Rarity::Epic, Rarity::Legendary };
            static constexpr core::Color4 colors[] = { {.25f,.65f,1,1}, {.3f,.85f,.5f,1}, {.4f,.9f,.5f,1}, {.7f,.7f,.7f,1}, {.75f,.4f,1,1}, {1,.65f,.2f,1} };
            for (std::uint32_t i = 0; i < 6; ++i) out.loot.push_back({ 1000 + i, names[i], { 8.0f + i * 5.0f, 0, (i % 2 ? -1.0f : 1.0f) * (4.0f + i) }, 10.0f + i * 5.0f, rarities[i], categories[i], colors[i] });
        }
        out.world = { {2001, EntityCategory::World, {25,0,12}, 27.7f, "Observation point" }, {2002, EntityCategory::World, {-32,0,18}, 36.7f, "Supply station"} };
        if (m_scenario == SyntheticScenario::MissingData && !out.players.empty()) out.players.back().origin.x = std::numeric_limits<float>::quiet_NaN();
        out.frame = m_feed.frame();
        out.viewport = viewport;
        return true;
    }
private:
    MockGameFeed m_feed;
    SyntheticScenario m_scenario = SyntheticScenario::SmallGroup;
};

} // namespace

DataLoader::DataLoader(std::unique_ptr<IDataProvider> provider)
    : m_provider(provider ? std::move(provider) : std::make_unique<SyntheticProvider>()) {
    m_status.provider = m_provider->name();
}

void DataLoader::setScenario(SyntheticScenario scenario) noexcept {
    m_scenario = scenario;
    m_provider->setScenario(scenario);
}

DataLoader::~DataLoader() { stop(); }

bool DataLoader::start() noexcept {
    if (m_status.running) return true;
    m_status.error.clear();
    if (!m_provider->start()) {
        m_status.error = "Provider failed to initialize.";
        return false;
    }
    m_status.running = true;
    m_windowStart = std::chrono::steady_clock::now();
    return true;
}

void DataLoader::stop() noexcept {
    if (!m_status.running) return;
    m_provider->stop();
    m_status.running = false;
}

std::size_t DataLoader::validate(const ProviderFrame& frame) noexcept {
    if (frame.players.empty() || !std::isfinite(frame.viewport.x) ||
        !std::isfinite(frame.viewport.y) || frame.viewport.x <= 0 || frame.viewport.y <= 0) return 1;
    std::size_t errors = 0;
    bool localFound = false;
    for (const auto& player : frame.players) {
        if (player.id == 0 || player.name.empty() || !std::isfinite(player.origin.x) ||
            !std::isfinite(player.origin.y) || !std::isfinite(player.origin.z) ||
            !std::isfinite(player.health01) || player.health01 < 0 || player.health01 > 1) ++errors;
        if (player.isLocal) { if (localFound) ++errors; localFound = true; }
    }
    for (const auto& loot : frame.loot) {
        if (loot.id == 0 || loot.itemName.empty() || !std::isfinite(loot.position.x) ||
            !std::isfinite(loot.position.y) || !std::isfinite(loot.position.z) ||
            !std::isfinite(loot.distance) || loot.distance < 0.0f) ++errors;
    }
    for (const auto& entity : frame.world) {
        if (entity.id == 0 || entity.displayLabel.empty() || !std::isfinite(entity.position.x) ||
            !std::isfinite(entity.position.y) || !std::isfinite(entity.position.z) ||
            !std::isfinite(entity.distance) || entity.distance < 0.0f) ++errors;
    }
    return errors + (localFound ? 0u : 1u);
}

bool DataLoader::update(float dtSeconds, Vec2 viewport) noexcept {
    if (!m_status.running) { m_status.error = "Provider is stopped."; return false; }
    ProviderFrame next;
    std::string error;
    if (!m_provider->acquire(dtSeconds, viewport, next, error)) {
        m_status.error = error.empty() ? "Data acquisition failed." : std::move(error);
        return false;
    }
    m_status.validationErrors = validate(next);
    if (m_status.validationErrors) { m_status.error = "Provider returned invalid records."; return false; }
    m_frame = std::move(next);
    m_status.error.clear();
    m_status.playerRecords = m_frame.players.size();
    m_status.lootRecords = m_frame.loot.size();
    m_status.worldRecords = m_frame.world.size();
    m_status.records = m_status.playerRecords + m_status.lootRecords + m_status.worldRecords;
    m_status.lastUpdate = std::chrono::steady_clock::now();
    ++m_windowUpdates;
    const auto elapsed = std::chrono::duration<double>(m_status.lastUpdate - m_windowStart).count();
    if (elapsed >= 1.0) { m_status.updatesPerSecond = m_windowUpdates / elapsed; m_windowUpdates = 0; m_windowStart = m_status.lastUpdate; }
    return true;
}

} // namespace krk::data
