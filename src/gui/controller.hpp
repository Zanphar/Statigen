#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "site.hpp"

namespace sg::gui {

enum class LogLevel { Info, Muted, Ok, Warn, Error, Accent };

// Everything the command line exposes as build/serve options.
struct AppOptions {
    std::string source;
    std::string outputOverride;
    bool drafts = false;
    bool minify = false;
    bool checkLinks = false;
    bool watch = true;
    std::string style;    // empty: use the site's statigen.toml
    std::string pattern;
    std::string paperMargin;  // empty, "accent" or "red"
    int paperGrid = 0;        // 0: follow statigen.toml, else 8-64
    int port = 4000;
    std::string host = "127.0.0.1";
};

struct BuildOutcome {
    bool ok = false;
    std::string error;
    BuildStats stats;
    std::vector<std::string> warnings;
    std::vector<std::string> notes;
    std::string outputDir;
    std::string title;
    std::string baseUrl;
};

struct Settings {
    AppOptions options;
    std::vector<std::string> recents;
};

std::string settingsPath();
Settings loadSettings();
void saveSettings(const Settings& settings);
bool siteLooksValid(const std::string& dir);

// Runs the same engine the CLI uses, synchronously, so the UI can display real
// stats and warnings. Serving runs on its own thread and can be stopped.
class Controller {
public:
    using LogFn = std::function<void(LogLevel, const std::string&)>;

    Controller() = default;
    ~Controller();
    Controller(const Controller&) = delete;
    Controller& operator=(const Controller&) = delete;

    BuildOutcome build(const AppOptions& options);
    bool createSite(const std::string& dir, std::string& error);

    bool startServe(const AppOptions& options, LogFn log, std::function<void(int)> onListening,
                    std::string& error);
    // Stops a running server and starts again with the new paths/options.
    bool restartServe(const AppOptions& options, LogFn log,
                      std::function<void(int)> onListening, std::string& error);
    void stopServe();
    // Rebuilds a running server with new options (a theme switch) without a file
    // change; the served pages are reloaded through the live-reload revision.
    void refreshServe(const AppOptions& options);
    bool serving() const { return serving_.load(); }
    // The folder compiled for the current server, once its first build finishes.
    std::string servedOutputDir();

    static std::string summaryLine(const BuildStats& stats);

private:
    std::atomic<bool> stop_{false};
    std::atomic<bool> serving_{false};
    std::atomic<bool> refresh_{false};
    std::mutex serveMutex_;
    AppOptions serveOptions_;
    std::string serveOutputDir_;
    std::thread thread_;
};

}  // namespace sg::gui
