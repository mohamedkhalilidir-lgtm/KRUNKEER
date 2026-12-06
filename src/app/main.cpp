//
// app/main.cpp — Entry point.
//
// Kept deliberately thin: build the options, hand control to Application,
// report a startup failure through the logger, and let RAII do teardown.
//

#include "app/Entry.h"
#include "app/Application.h"
#include "core/Logger.h"

#include <cstdlib>
#include <filesystem>
#include <string>
#include <utility>

namespace {

// %APPDATA%\KRUNKEER\logs\krunkeer.log — a GUI process has no console, so
// the file sink is the only place startup and shutdown can be inspected.
std::filesystem::path defaultLogPath() {
    std::filesystem::path base;
    if (const char* appdata = std::getenv("APPDATA"); appdata != nullptr && *appdata != '\0') {
        base = std::filesystem::path(appdata);
    } else {
        std::error_code ec;
        base = std::filesystem::current_path(ec);
        if (ec) base = ".";
    }
    base /= "KRUNKEER";
    base /= "logs";
    base /= "krunkeer.log";
    return base;
}

} // namespace

extern "C" int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
    return krk::app::runOverlay(0, nullptr);
}

namespace krk::app {

int runOverlay(int /*argc*/, char** /*argv*/) noexcept {
    core::App::Options options{};
    options.logger.name     = "krunkeer";
    options.logger.level    = "info";
    options.logger.console  = true;
    options.logger.filePath = defaultLogPath();
    options.activeProfile   = "default";

    Application application{ std::move(options) };

    const core::Status status = application.initialize();
    if (!status) {
        application.app().logger().error(
            std::string("Startup failed: ") + status.error().message);
        return 1;
    }

    return application.run();
}

} // namespace krk::app
