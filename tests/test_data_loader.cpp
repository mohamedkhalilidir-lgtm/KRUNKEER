#include "TestHarness.h"
#include "data/DataLoader.h"

using namespace krk::data;

KRK_TEST(DataLoader_StartsSyntheticProvider) {
    DataLoader loader;
    KRK_REQUIRE(loader.start());
    KRK_REQUIRE(loader.status().running);
    KRK_REQUIRE(loader.update(1.0f / 60.0f, Vec2{1280, 720}));
    KRK_REQUIRE_EQ(loader.status().playerRecords, 5u);
    KRK_REQUIRE_EQ(loader.status().records, 7u);
}

KRK_TEST(DataLoader_StopsAndReportsUnavailable) {
    DataLoader loader;
    KRK_REQUIRE(!loader.update(0.016f, Vec2{1280, 720}));
    KRK_REQUIRE(!loader.status().error.empty());
}

KRK_TEST(DataLoader_PreservesConsistentSnapshot) {
    DataLoader loader;
    KRK_REQUIRE(loader.start());
    KRK_REQUIRE(loader.update(0.016f, Vec2{900, 600}));
    const auto& frame = loader.frame();
    KRK_REQUIRE_EQ(frame.players.size(), loader.status().playerRecords);
    KRK_REQUIRE_EQ(frame.viewport.x, 900.0f);
    KRK_REQUIRE(frame.players.front().isLocal);
}

KRK_TEST(DataLoader_SyntheticScenariosAndEntityCounts) {
    DataLoader loader;
    KRK_REQUIRE(loader.start());
    loader.setScenario(SyntheticScenario::MixedLoot);
    KRK_REQUIRE(loader.update(1.0f / 60.0f, Vec2{1280, 720}));
    KRK_REQUIRE_EQ(loader.frame().loot.size(), 6u);
    KRK_REQUIRE_EQ(loader.frame().world.size(), 2u);
    KRK_REQUIRE_EQ(loader.status().records, 19u);
    loader.setScenario(SyntheticScenario::LargeGroup);
    KRK_REQUIRE(loader.update(1.0f / 60.0f, Vec2{1280, 720}));
    KRK_REQUIRE_EQ(loader.status().playerRecords, 51u);
}

KRK_TEST(DataLoader_RejectsSyntheticInvalidScenario) {
    DataLoader loader;
    KRK_REQUIRE(loader.start());
    loader.setScenario(SyntheticScenario::MissingData);
    KRK_REQUIRE(!loader.update(1.0f / 60.0f, Vec2{1280, 720}));
    KRK_REQUIRE(loader.status().validationErrors > 0u);
}

