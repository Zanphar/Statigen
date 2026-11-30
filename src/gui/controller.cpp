#include "controller.hpp"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <sstream>

#include "common.hpp"
#include "config.hpp"
#include "scaffold.hpp"
#include "server.hpp"

#if defined(_WIN32)
#include <windows.h>
#endif

namespace sg::gui {
namespace {

BuildOptions toBuildOptions(const AppOptions& options) {
    BuildOptions out;
    out.drafts = options.drafts;
    out.minify = options.minify;
    out.checkLinks = options.checkLinks;
    out.verbose = true;
    out.outputDir = options.outputOverride;
    out.style = options.style;
    out.pattern = options.pattern;
    out.paperMargin = options.paperMargin;
    out.paperGrid = options.paperGrid;
    return out;
}

std::string secondsText(double seconds) {
    std::ostringstream ss;
    ss << std::fixed << std::setprecision(seconds < 0.1 ? 3 : 2) << seconds;
    return ss.str();
}

std::string boolText(bool value) { return value ? "1" : "0"; }

}  // namespace

std::string settingsPath() {
#if defined(_WIN32)
    wchar_t buffer[32768];
    const DWORD length = GetEnvironmentVariableW(L"APPDATA", buffer, 32768);
    if (length > 0 && length < 32768) {
        return toUtf8(fs::path(std::wstring(buffer, length)) / L"Statigen" / L"studio.ini");
    }
#endif
    return toUtf8(fs::current_path() / "statigen-studio.ini");
}

Settings loadSettings() {
    Settings settings;
    std::ifstream in(settingsPath(), std::ios::binary);
    if (!in) return settings;
    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = trim(line.substr(0, eq));
        const std::string value = trim(line.substr(eq + 1));
        if (key == "source") settings.options.source = value;
        else if (key == "output") settings.options.outputOverride = value;
        else if (key == "drafts") settings.options.drafts = value == "1";
        else if (key == "minify_html") settings.options.minify = value == "1";
        else if (key == "check_links") settings.options.checkLinks = value == "1";
        else if (key == "watch") settings.options.watch = value == "1";
        else if (key == "port") settings.options.port = std::atoi(value.c_str());
        else if (key == "host") settings.options.host = value;
        else if (key == "style") settings.options.style = value;
        else if (key == "pattern") settings.options.pattern = value;
        else if (key == "paper_margin") settings.options.paperMargin = value;
        else if (key == "paper_grid") settings.options.paperGrid = std::atoi(value.c_str());
        else if (key == "recent" && !value.empty()) settings.recents.push_back(value);
    }
    if (settings.options.port <= 0 || settings.options.port > 65535) settings.options.port = 4000;
    if (settings.options.host.empty()) settings.options.host = "127.0.0.1";
    if (settings.options.paperMargin != "red" && settings.options.paperMargin != "accent") {
        // Unset: follow the site's own paper_margin.
        settings.options.paperMargin.clear();
    }
    if (settings.options.paperGrid < 8 || settings.options.paperGrid > 64) {
        // Unset: follow the site's own paper_grid.
        settings.options.paperGrid = 0;
    }
    return settings;
}

void saveSettings(const Settings& settings) {
    const fs::path path = toPath(settingsPath());
    ensureDir(path.parent_path());
    std::ostringstream out;
    out << "# Statigen Studio settings\n";
    out << "source=" << settings.options.source << "\n";
    out << "output=" << settings.options.outputOverride << "\n";
    out << "drafts=" << boolText(settings.options.drafts) << "\n";
    out << "minify_html=" << boolText(settings.options.minify) << "\n";
    out << "check_links=" << boolText(settings.options.checkLinks) << "\n";
    out << "watch=" << boolText(settings.options.watch) << "\n";
    out << "port=" << settings.options.port << "\n";
    out << "host=" << settings.options.host << "\n";
    out << "style=" << settings.options.style << "\n";
    out << "pattern=" << settings.options.pattern << "\n";
    out << "paper_margin=" << settings.options.paperMargin << "\n";
    out << "paper_grid=" << (settings.options.paperGrid >= 8 ? settings.options.paperGrid : 0) << "\n";
    for (const auto& recent : settings.recents) out << "recent=" << recent << "\n";
    writeFile(path, out.str());
}

bool siteLooksValid(const std::string& dir) {
    if (dir.empty()) return false;
    const fs::path root = toPath(dir);
    for (const char* name : {"statigen.toml", "site.toml", "config.toml"}) {
        if (isRegularFile(root / name)) return true;
    }
    return false;
}

Controller::~Controller() { stopServe(); }

BuildOutcome Controller::build(const AppOptions& options) {
    BuildOutcome outcome;
    Site site(options.source, toBuildOptions(options));
    std::string error;
    if (!site.load(error)) {
        outcome.error = error;
        return outcome;
    }
    outcome.title = site.config().title;
    outcome.baseUrl = site.config().baseUrl;
    if (!site.build(error)) {
        outcome.error = error;
        return outcome;
    }
    outcome.ok = true;
    outcome.stats = site.stats();
    outcome.warnings = site.warnings();
    outcome.notes = site.notes();
    outcome.outputDir = site.outputDir();
    return outcome;
}

bool Controller::createSite(const std::string& dir, std::string& error) {
    return writeScaffold(dir, error, nullptr);
}

bool Controller::startServe(const AppOptions& options, LogFn log,
                            std::function<void(int)> onListening, std::string& error) {
    if (serving_.load()) {
        error = "the server is already running";
        return false;
    }

    Config config;
    if (!loadConfig(options.source, config, error)) return false;

    stop_ = false;
    refresh_ = false;
    {
        std::lock_guard<std::mutex> lock(serveMutex_);
        serveOptions_ = options;
        serveOutputDir_.clear();
    }
    serving_ = true;
    thread_ = std::thread([this, options, log, onListening]() {
        auto emit = [&](LogLevel level, const std::string& text) {
            if (log) log(level, text);
        };

        Site site(options.source, toBuildOptions(options));
        std::string buildError;
        if (!site.load(buildError) || !site.build(buildError)) {
            emit(LogLevel::Error, buildError.empty() ? "build failed" : buildError);
            serving_ = false;
            return;
        }
        {
            std::lock_guard<std::mutex> lock(serveMutex_);
            serveOutputDir_ = site.outputDir();
        }
        emit(LogLevel::Ok, "  " + summaryLine(site.stats()));
        for (const auto& note : site.notes()) emit(LogLevel::Muted, "  " + note);
        for (const auto& warning : site.warnings()) emit(LogLevel::Warn, "  " + warning);

        ServeOptions serve;
        serve.outputDir = site.outputDir();
        serve.host = options.host;
        serve.port = options.port;
        serve.watch = options.watch;

        const std::string root = toUtf8(fs::absolute(toPath(options.source)));
        serve.watchDirs = {
            toUtf8(toPath(root) / toPath(site.config().contentDir)),
            toUtf8(toPath(root) / toPath(site.config().templatesDir)),
            toUtf8(toPath(root) / toPath(site.config().staticDir)),
        };
        for (const char* name : {"statigen.toml", "site.toml", "config.toml"}) {
            const fs::path candidate = toPath(root) / name;
            if (isRegularFile(candidate)) serve.watchFiles.push_back(toUtf8(candidate));
        }

        serve.stop = &stop_;
        serve.refresh = &refresh_;
        serve.log = [&](const std::string& line) { emit(LogLevel::Muted, line); };
        serve.onListening = onListening;

        auto rebuild = [&]() -> std::string {
            AppOptions current;
            {
                std::lock_guard<std::mutex> lock(serveMutex_);
                current = serveOptions_;
            }
            Site next(current.source, toBuildOptions(current));
            std::string nextError;
            if (!next.load(nextError)) return nextError;
            if (!next.build(nextError)) return nextError;
            emit(LogLevel::Ok, "  " + summaryLine(next.stats()));
            return std::string();
        };

        serveSite(serve, rebuild);
        serving_ = false;
    });
    return true;
}

bool Controller::restartServe(const AppOptions& options, LogFn log,
                              std::function<void(int)> onListening, std::string& error) {
    stopServe();
    return startServe(options, log, onListening, error);
}

void Controller::refreshServe(const AppOptions& options) {
    if (!serving_.load()) return;
    {
        std::lock_guard<std::mutex> lock(serveMutex_);
        serveOptions_ = options;
    }
    refresh_ = true;
}

void Controller::stopServe() {
    stop_ = true;
    if (thread_.joinable()) thread_.join();
    serving_ = false;
}

std::string Controller::servedOutputDir() {
    std::lock_guard<std::mutex> lock(serveMutex_);
    return serveOutputDir_;
}

std::string Controller::summaryLine(const BuildStats& stats) {
    std::ostringstream line;
    line << stats.pages << " page" << (stats.pages == 1 ? "" : "s");
    if (stats.sections > 0) line << ", " << stats.sections << " section" << (stats.sections == 1 ? "" : "s");
    if (stats.tagPages > 0) line << ", " << stats.tagPages << " tag page" << (stats.tagPages == 1 ? "" : "s");
    if (stats.assets > 0) line << ", " << stats.assets << " asset" << (stats.assets == 1 ? "" : "s");
    if (stats.outputs > 0) line << ", " << stats.outputs << " files";
    line << " \xC2\xB7 " << secondsText(stats.seconds) << " s";
    return line.str();
}

}  // namespace sg::gui
