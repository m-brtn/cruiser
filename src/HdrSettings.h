#pragma once

#include <quench/app/App.h>
#include <quench/core/FileSystem.h>
#include <quench/core/Log.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <sstream>
#include <string>

namespace demo {

struct HdrSettings {
    using App = quench::app::App;
    using Mode = quench::app::HdrMode;

    int highlights = 100; // Percentage of the display's range above paper white.

    void init(App& app) {
        if (!preferencesEnabled(app) || !quench::fs::userExists(file)) return;
        const auto data = quench::fs::readUserText(file);
        if (!data) return;
        std::istringstream input(*data);
        std::string mode;
        int value;
        char extra;
        if (!(input >> mode >> value) || input >> extra || value < 0 || value > 100) return;
        if (mode == "off") savedMode = Mode::Off;
        else if (mode == "auto") savedMode = Mode::Auto;
        else if (mode == "on") savedMode = Mode::On;
        else return;
        highlights = value;
        // A command-line override lasts for this run, even if the player adjusts highlights.
        for (const auto& arg : app.arguments())
            if (arg == "--hdr" || arg.starts_with("--hdr=")) return;
        app.setHdrMode(savedMode);
    }

    void setMode(App& app, Mode mode) {
        savedMode = mode;
        app.setHdrMode(mode);
        save(app);
    }

    void save(const App& app) const {
        if (!preferencesEnabled(app)) return;
        const auto data = std::format("{} {}\n", quench::app::hdrModeName(savedMode), std::clamp(highlights, 0, 100));
        if (auto result = quench::fs::writeUserText(file, data); !result)
            quench::log::warning("cruiser", "HDR preferences: {}", result.error());
    }

    quench::gpu::DisplayOutput output(quench::gpu::DisplayOutput display) const {
        if (display.hdr())
            display.headroom = std::lerp(1.f, std::max(1.f, display.headroom), std::clamp(highlights, 0, 100) / 100.f);
        return display;
    }

private:
    static constexpr auto file = "cruiser-hdr-v1.txt";
    Mode savedMode = Mode::Off;

    static bool preferencesEnabled(const App& app) {
        const auto args = app.arguments();
        return !app.scripted() && std::ranges::find(args, "--no-settings") == args.end();
    }
};

} // namespace demo
