// Lifecycle: module ordering, rollback, state transitions, RAII teardown.

#include "TestHarness.h"
#include "core/App.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace krk::core;

namespace {

class TemporaryDir {
public:
    TemporaryDir() {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        m_path = std::filesystem::temp_directory_path() /
                 ("KRUNKEER_life_" + std::to_string(stamp));
    }
    ~TemporaryDir() {
        std::error_code ec;
        std::filesystem::remove_all(m_path, ec);
    }
    const std::filesystem::path& path() const noexcept { return m_path; }

private:
    std::filesystem::path m_path;
};

class FakeModule final : public IModule {
public:
    FakeModule(std::string moduleName, std::vector<std::string>& journal, bool fail)
        : m_name(std::move(moduleName)), m_journal(journal), m_fail(fail) {}

    std::string_view name() const noexcept override { return m_name; }

    Status initialize(ModuleContext&) override {
        m_journal.push_back("init:" + m_name);
        if (m_fail) {
            return Status(ErrorCode::ModuleFailure, m_name + " exploded");
        }
        return Status::ok();
    }

    void shutdown() noexcept override {
        m_journal.push_back("shutdown:" + m_name);
    }

private:
    std::string               m_name;
    std::vector<std::string>& m_journal;
    bool                      m_fail;
};

App::Options testOptions(const std::filesystem::path& dir) {
    App::Options options{};
    options.logger.name    = "lifecycle-test";
    options.logger.console = false;
    options.profileDirectory = dir;
    options.activeProfile  = "default";
    return options;
}

} // namespace

KRK_TEST(Lifecycle_ModulesInitializeInOrderAndShutDownInReverse) {
    TemporaryDir temp;
    std::vector<std::string> journal;

    {
        App app(testOptions(temp.path()));
        KRK_REQUIRE(app.addModule(std::make_unique<FakeModule>("a", journal, false)));
        KRK_REQUIRE(app.addModule(std::make_unique<FakeModule>("b", journal, false)));
        KRK_REQUIRE(app.addModule(std::make_unique<FakeModule>("c", journal, false)));

        const Status status = app.initialize();
        KRK_REQUIRE(status);
        KRK_REQUIRE_EQ(app.state(), AppState::Initialized);

        app.markRunning();
        KRK_REQUIRE_EQ(app.state(), AppState::Running);
    } // destructor must run shutdown

    KRK_REQUIRE_EQ(journal.size(), 6u);
    KRK_REQUIRE_EQ(journal[0], std::string("init:a"));
    KRK_REQUIRE_EQ(journal[1], std::string("init:b"));
    KRK_REQUIRE_EQ(journal[2], std::string("init:c"));
    KRK_REQUIRE_EQ(journal[3], std::string("shutdown:c"));
    KRK_REQUIRE_EQ(journal[4], std::string("shutdown:b"));
    KRK_REQUIRE_EQ(journal[5], std::string("shutdown:a"));
}

KRK_TEST(Lifecycle_DoubleInitializeIsRejected) {
    TemporaryDir temp;
    std::vector<std::string> journal;

    App app(testOptions(temp.path()));
    KRK_REQUIRE(app.addModule(std::make_unique<FakeModule>("only", journal, false)));

    KRK_REQUIRE(app.initialize());
    KRK_REQUIRE_EQ(app.state(), AppState::Initialized);

    const Status second = app.initialize();
    KRK_REQUIRE(!second);
    KRK_REQUIRE_EQ(second.code(), ErrorCode::AlreadyInitialized);

    // The failed second call must not re-run module init.
    KRK_REQUIRE_EQ(journal.size(), 1u);
    KRK_REQUIRE_EQ(app.state(), AppState::Initialized);
}

KRK_TEST(Lifecycle_ShutdownIsIdempotent) {
    TemporaryDir temp;
    std::vector<std::string> journal;

    App app(testOptions(temp.path()));
    KRK_REQUIRE(app.addModule(std::make_unique<FakeModule>("m", journal, false)));
    KRK_REQUIRE(app.initialize());

    app.shutdown();
    KRK_REQUIRE_EQ(app.state(), AppState::Shutdown);
    app.shutdown();
    KRK_REQUIRE_EQ(app.state(), AppState::Shutdown);

    KRK_REQUIRE_EQ(journal.size(), 2u); // one init, one shutdown
}

KRK_TEST(Lifecycle_FailingModuleRollsBackEarlierModules) {
    TemporaryDir temp;
    std::vector<std::string> journal;

    App app(testOptions(temp.path()));
    KRK_REQUIRE(app.addModule(std::make_unique<FakeModule>("ok1", journal, false)));
    KRK_REQUIRE(app.addModule(std::make_unique<FakeModule>("boom", journal, true)));
    KRK_REQUIRE(app.addModule(std::make_unique<FakeModule>("never", journal, false)));

    const Status status = app.initialize();
    KRK_REQUIRE(!status);
    KRK_REQUIRE_EQ(status.code(), ErrorCode::ModuleFailure);
    KRK_REQUIRE_EQ(app.state(), AppState::Failed);

    KRK_REQUIRE_EQ(journal.size(), 3u);
    KRK_REQUIRE_EQ(journal[0], std::string("init:ok1"));
    KRK_REQUIRE_EQ(journal[1], std::string("init:boom"));
    KRK_REQUIRE_EQ(journal[2], std::string("shutdown:ok1"));

    // "never" must not have been initialized, and rollback is not repeated.
    app.shutdown();
    KRK_REQUIRE_EQ(journal.size(), 3u);
}

KRK_TEST(Lifecycle_ModulesCannotBeAddedAfterInitialize) {
    TemporaryDir temp;
    std::vector<std::string> journal;

    App app(testOptions(temp.path()));
    KRK_REQUIRE(app.initialize());

    const Status late = app.addModule(std::make_unique<FakeModule>("late", journal, false));
    KRK_REQUIRE(!late);
    KRK_REQUIRE_EQ(late.code(), ErrorCode::InvalidState);
    KRK_REQUIRE(journal.empty());
}

KRK_TEST(Lifecycle_DuplicateModuleNamesRejected) {
    TemporaryDir temp;
    std::vector<std::string> journal;

    App app(testOptions(temp.path()));
    KRK_REQUIRE(app.addModule(std::make_unique<FakeModule>("dup", journal, false)));

    const Status second = app.addModule(std::make_unique<FakeModule>("dup", journal, false));
    KRK_REQUIRE(!second);
    KRK_REQUIRE_EQ(second.code(), ErrorCode::InvalidArgument);
}

KRK_TEST(Lifecycle_MissingProfileUsesDefaultsAndStillInitializes) {
    TemporaryDir temp;
    std::vector<std::string> journal;

    App app(testOptions(temp.path()));
    KRK_REQUIRE(app.addModule(std::make_unique<FakeModule>("m", journal, false)));
    KRK_REQUIRE(app.initialize());

    KRK_REQUIRE_EQ(app.state(), AppState::Initialized);
    KRK_REQUIRE_EQ(app.profile().esp.enabled, true);
    KRK_REQUIRE_EQ(app.profile().name, std::string("default"));
}

KRK_TEST(Lifecycle_CorruptProfileDoesNotBlockStartup) {
    TemporaryDir temp;
    std::filesystem::create_directories(temp.path());
    {
        std::ofstream profile(temp.path() / "default.json", std::ios::binary);
        profile << "{ garbage";
    }

    std::vector<std::string> journal;
    App app(testOptions(temp.path()));
    KRK_REQUIRE(app.addModule(std::make_unique<FakeModule>("m", journal, false)));

    KRK_REQUIRE(app.initialize());
    KRK_REQUIRE_EQ(app.state(), AppState::Initialized);
    KRK_REQUIRE_EQ(app.profile().esp.enabled, true); // sane defaults, not garbage
}

KRK_TEST(Lifecycle_ShutdownPersistsActiveProfile) {
    TemporaryDir temp;
    std::vector<std::string> journal;

    App app(testOptions(temp.path()));
    KRK_REQUIRE(app.addModule(std::make_unique<FakeModule>("m", journal, false)));
    KRK_REQUIRE(app.initialize());

    app.profile().ui.uiScale = 1.75f;
    app.shutdown();

    KRK_REQUIRE(std::filesystem::exists(temp.path() / "default.json"));

    Logger log{ LoggerOptions{ .name = "reload", .console = false } };
    ConfigStore reopened(log, temp.path());
    const Result<Profile> reloaded = reopened.load("default");
    KRK_REQUIRE(reloaded);
    KRK_REQUIRE_NEAR(reloaded->ui.uiScale, 1.75f, 1e-3);
}
