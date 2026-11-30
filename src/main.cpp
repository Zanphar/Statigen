// Statigen - a fast, self-contained static site generator.
#include <algorithm>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "common.hpp"
#include "config.hpp"
#include "scaffold.hpp"
#include "server.hpp"
#include "site.hpp"
#include "themes.hpp"

#if defined(_WIN32)
#include <windows.h>
#include <shellapi.h>
#endif

using namespace sg;

namespace {

bool gColor = false;

std::string bold(const std::string& s) { return gColor ? "\x1b[1m" + s + "\x1b[0m" : s; }
std::string dim(const std::string& s) { return gColor ? "\x1b[2m" + s + "\x1b[0m" : s; }
std::string green(const std::string& s) { return gColor ? "\x1b[32m" + s + "\x1b[0m" : s; }
std::string yellow(const std::string& s) { return gColor ? "\x1b[33m" + s + "\x1b[0m" : s; }
std::string red(const std::string& s) { return gColor ? "\x1b[31m" + s + "\x1b[0m" : s; }

void setupConsole() {
#if defined(_WIN32)
    SetConsoleOutputCP(CP_UTF8);
    const HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (handle != INVALID_HANDLE_VALUE && GetConsoleMode(handle, &mode)) {
        SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
        gColor = true;
    }
#else
    gColor = std::getenv("NO_COLOR") == nullptr;
#endif
}

void printHelp() {
    std::cout << bold("Statigen " + std::string(kVersion)) << " - a fast, self-contained static site generator\n\n";
    std::cout << bold("Usage\n");
    std::cout << "  statigen [build] [options]      Build the site\n";
    std::cout << "  statigen serve [options]        Build, serve locally, rebuild on change\n";
    std::cout << "  statigen init [directory]       Scaffold a new site\n";
    std::cout << "  statigen studio                 Launch the graphical front end\n\n";
    std::cout << bold("Options\n");
    std::cout << "  -s, --source DIR     Site root (default: current directory)\n";
    std::cout << "  -o, --output DIR     Override the output directory\n";
    std::cout << "      --drafts         Include pages marked `draft: true`\n";
    std::cout << "      --minify         Minify HTML output\n";
    std::cout << "      --check-links    Report (and fail on) broken internal links\n";
    std::cout << "      --style NAME     Site style (corporate, business, romance, ...)\n";
    std::cout << "      --pattern NAME   Background pattern (grid, dots, diagonal, ...)\n";
    std::cout << "      --paper-margin M Paper margin: accent (default) or red\n";
    std::cout << "      --paper-grid N   Paper square size in pixels, 8-64 (default 24)\n";
    std::cout << "      --list-styles    List every style, pattern and paper margin\n";
    std::cout << "  -p, --port PORT      Dev server port (default 4000)\n";
    std::cout << "      --host HOST      Dev server bind address (default 127.0.0.1)\n";
    std::cout << "      --no-watch       Serve without rebuilding\n";
    std::cout << "  -q, --quiet          Only print errors\n";
    std::cout << "  -h, --help           Show this help\n";
    std::cout << "  -v, --version        Show the version\n\n";
    std::cout << bold("Project layout\n");
    std::cout << "  statigen.toml        Site configuration\n";
    std::cout << "  content/**/*.md      Markdown (or .html) pages with YAML front matter\n";
    std::cout << "  templates/*.html     Templates and layouts\n";
    std::cout << "  static/**            Copied verbatim into the output\n\n";
    std::cout << bold("Templates\n");
    std::cout << "  {{ page.title }} escapes HTML, {{{ page.content }}} does not.\n";
    std::cout << "  {{#pages}}...{{/pages}} iterates; {{^pages}}...{{/pages}} renders when empty.\n";
    std::cout << "  {{> partials/head.html }} includes a partial.\n";
    std::cout << "  {{! layout: base.html }} as the first line wraps this template in a layout.\n";
    std::cout << "  Filters: {{ title | upper }}, {{ date | date:%Y-%m-%d }}, {{ text | truncate:120 }}\n\n";
    std::cout << dim("Docs: README.md  |  Start here: statigen init my-site && cd my-site && statigen serve\n");
}

std::string formatSeconds(double seconds) {
    std::ostringstream ss;
    ss << std::fixed << std::setprecision(seconds < 0.1 ? 3 : 2) << seconds;
    return ss.str();
}

void printSummary(const Site& site, bool showFiles) {
    const BuildStats& stats = site.stats();
    std::ostringstream line;
    line << green("done") << "  " << stats.pages << " page" << (stats.pages == 1 ? "" : "s");
    if (stats.sections > 0) line << ", " << stats.sections << " section page" << (stats.sections == 1 ? "" : "s");
    if (stats.tagPages > 0) line << ", " << stats.tagPages << " tag page" << (stats.tagPages == 1 ? "" : "s");
    if (stats.assets > 0) line << ", " << stats.assets << " asset" << (stats.assets == 1 ? "" : "s");
    if (stats.outputs > 0) line << "  " << dim("(" + std::to_string(stats.outputs) + " files written)");
    line << "  " << dim(formatSeconds(stats.seconds) + "s");
    std::cout << line.str() << "\n";

    if (showFiles) std::cout << dim("  " + site.outputDir()) << "\n";

    for (const auto& note : site.notes()) {
        std::cout << "  " << dim("note") << " " << note << "\n";
    }

    const auto& warnings = site.warnings();
    const size_t limit = 20;
    for (size_t i = 0; i < warnings.size() && i < limit; ++i) {
        std::cout << "  " << yellow("warn") << " " << warnings[i] << "\n";
    }
    if (warnings.size() > limit) {
        std::cout << "  " << yellow("warn") << " ...and " << (warnings.size() - limit) << " more\n";
    }
    if (stats.brokenLinks > 0) {
        std::cout << "  " << red("error") << " " << stats.brokenLinks << " broken internal link(s)\n";
    }
}

int commandBuild(const std::string& source, const BuildOptions& options, bool quiet, bool showFiles) {
    Site site(source, options);
    std::string error;
    if (!site.load(error)) {
        std::cerr << red("error") << " " << error << "\n";
        return 1;
    }
    if (!site.build(error)) {
        std::cerr << red("error") << " " << error << "\n";
        return 1;
    }
    if (!quiet) {
        std::cout << bold(site.config().title) << " " << dim("-> " + site.outputDir()) << "\n";
        printSummary(site, showFiles);
    } else if (!site.warnings().empty()) {
        printSummary(site, false);
    }
    if (options.checkLinks && site.stats().brokenLinks > 0) return 2;
    return 0;
}

int commandServe(const std::string& source, BuildOptions options, const std::string& host, int port,
                 bool watch, bool quiet) {
    Site initial(source, options);
    std::string error;
    if (!initial.load(error)) {
        std::cerr << red("error") << " " << error << "\n";
        return 1;
    }
    if (!initial.build(error)) {
        std::cerr << red("error") << " " << error << "\n";
        return 1;
    }
    if (!quiet) printSummary(initial, true);

    const std::string root = toUtf8(fs::absolute(toPath(source)));
    const std::string contentDir = toUtf8(toPath(root) / toPath(initial.config().contentDir));
    const std::string templatesDir = toUtf8(toPath(root) / toPath(initial.config().templatesDir));
    const std::string staticDir = toUtf8(toPath(root) / toPath(initial.config().staticDir));

    ServeOptions serveOptions;
    serveOptions.outputDir = initial.outputDir();
    serveOptions.host = host;
    serveOptions.port = port;
    serveOptions.watch = watch;
    serveOptions.watchDirs = {contentDir, templatesDir, staticDir};
    for (const char* name : {"statigen.toml", "site.toml", "config.toml"}) {
        const fs::path candidate = toPath(root) / name;
        if (isRegularFile(candidate)) serveOptions.watchFiles.push_back(toUtf8(candidate));
    }

    auto rebuild = [source, options, quiet]() -> std::string {
        Site site(source, options);
        std::string err;
        if (!site.load(err)) return err;
        if (!site.build(err)) return err;
        if (!quiet) {
            std::ostringstream ss;
            ss << "  " << site.stats().pages << " pages in " << formatSeconds(site.stats().seconds) << "s";
            if (!site.warnings().empty()) ss << ", " << site.warnings().size() << " warning(s)";
            std::cout << ss.str() << "\n";
            for (size_t i = 0; i < site.warnings().size() && i < 5; ++i)
                std::cout << "  " << yellow("warn") << " " << site.warnings()[i] << "\n";
        }
        return std::string();
    };

    return serveSite(serveOptions, rebuild);
}

int launchStudio() {
#if defined(_WIN32)
    wchar_t module[MAX_PATH];
    const DWORD length = GetModuleFileNameW(nullptr, module, MAX_PATH);
    if (length > 0 && length < MAX_PATH) {
        std::wstring path(module, length);
        const size_t slash = path.find_last_of(L"\\/");
        const std::wstring directory = slash == std::wstring::npos ? L"" : path.substr(0, slash);
        const std::wstring studio = directory + L"\\statigen-studio.exe";
        if (GetFileAttributesW(studio.c_str()) != INVALID_FILE_ATTRIBUTES) {
            // Launch in the caller's directory so the GUI picks up the site here.
            wchar_t workingDirectory[MAX_PATH] = L"";
            GetCurrentDirectoryW(MAX_PATH, workingDirectory);
            const HINSTANCE result =
                ShellExecuteW(nullptr, L"open", studio.c_str(), nullptr,
                              workingDirectory[0] ? workingDirectory : directory.c_str(),
                              SW_SHOWNORMAL);
            if (reinterpret_cast<INT_PTR>(result) > 32) return 0;
            std::cerr << red("error") << " could not launch " << toUtf8(fs::path(studio)) << "\n";
            return 1;
        }
    }
    std::cerr << red("error") << " statigen-studio.exe was not found next to this executable\n";
    std::cerr << "  build it with: ./build.sh --gui\n";
    return 1;
#else
    std::cout << "The graphical front end is built for Windows (statigen-studio).\n";
    return 0;
#endif
}

void printThemes() {
    auto pad = [](const std::string& id) {
        return std::string(2 + std::max<size_t>(0, 14 - id.size()), ' ');
    };
    std::cout << bold("Styles\n");
    for (const auto& preset : themeStyles()) {
        std::cout << "  " << preset.id << pad(preset.id) << preset.label << "\n";
    }
    std::cout << "\n" << bold("Patterns\n");
    for (const auto& preset : themePatterns()) {
        std::cout << "  " << preset.id << pad(preset.id) << preset.label << "\n";
    }
    std::cout << "\n" << bold("Paper margin\n");
    for (const auto& preset : themePaperMargins()) {
        std::cout << "  " << preset.id << pad(preset.id) << preset.label << "\n";
    }
    std::cout << "\n  Use with: statigen build --style corporate --pattern paper\n";
    std::cout << "            statigen build --pattern paper --paper-margin red\n";
}

int commandInit(const std::string& target, bool quiet, const std::string& style,
                const std::string& pattern) {
    if (!style.empty() && !isKnownStyle(style)) {
        std::cerr << red("error") << " unknown style " << style << " (try --list-styles)\n";
        return 1;
    }
    if (!pattern.empty() && !isKnownPattern(pattern)) {
        std::cerr << red("error") << " unknown pattern " << pattern << " (try --list-styles)\n";
        return 1;
    }
    std::string error;
    std::vector<std::string> created;
    if (!writeScaffold(target, error, &created)) {
        std::cerr << red("error") << " " << error << "\n";
        return 1;
    }
    if (!style.empty() || !pattern.empty()) {
        // Record the choice in the new configuration file.
        const fs::path configPath = toPath(target) / "statigen.toml";
        std::string text = readFile(configPath);
        if (!style.empty()) text = replaceAll(text, "style = \"default\"", "style = \"" + style + "\"");
        if (!pattern.empty()) text = replaceAll(text, "pattern = \"none\"", "pattern = \"" + pattern + "\"");
        writeFile(configPath, text);
    }
    if (!quiet) {
        std::cout << green("created") << " " << created.size() << " files in " << bold(target) << "\n\n";
        std::cout << "  Next steps:\n";
        if (!target.empty() && target != ".") std::cout << "    cd " << target << "\n";
        std::cout << "    statigen serve\n\n";
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    setupConsole();

    std::string command = "build";
    std::string source = ".";
    std::string outputOverride;
    std::string host = "127.0.0.1";
    int port = 4000;
    bool drafts = false;
    bool minify = false;
    bool checkLinks = false;
    bool watch = true;
    bool quiet = false;
    bool showFiles = true;
    std::string styleId;
    std::string patternId;
    std::string paperMarginId;
    int paperGrid = 0;
    bool listStyles = false;
    bool commandSet = false;
    std::vector<std::string> positional;

    auto requireValue = [&](int& i, const std::string& flag) -> std::string {
        if (i + 1 >= argc) {
            std::cerr << red("error") << " " << flag << " needs a value\n";
            std::exit(1);
        }
        return argv[++i];
    };

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-h" || arg == "--help" || arg == "help") {
            printHelp();
            return 0;
        }
        if (arg == "-v" || arg == "--version" || arg == "version") {
            std::cout << "statigen " << kVersion << "\n";
            return 0;
        }
        if (arg == "-s" || arg == "--source") {
            source = requireValue(i, arg);
            continue;
        }
        if (arg == "-o" || arg == "--output") {
            outputOverride = requireValue(i, arg);
            continue;
        }
        if (arg == "--drafts") {
            drafts = true;
            continue;
        }
        if (arg == "--minify") {
            minify = true;
            continue;
        }
        if (arg == "--check-links") {
            checkLinks = true;
            continue;
        }
        if (arg == "--style") {
            styleId = requireValue(i, arg);
            continue;
        }
        if (arg == "--pattern") {
            patternId = requireValue(i, arg);
            continue;
        }
        if (arg == "--paper-margin") {
            paperMarginId = requireValue(i, arg);
            continue;
        }
        if (arg == "--paper-grid") {
            paperGrid = std::atoi(requireValue(i, arg).c_str());
            if (paperGrid < 8 || paperGrid > 64) {
                std::cerr << red("error") << " --paper-grid must be between 8 and 64\n";
                return 1;
            }
            continue;
        }
        if (arg == "--list-styles") {
            listStyles = true;
            continue;
        }
        if (arg == "--no-watch") {
            watch = false;
            continue;
        }
        if (arg == "-q" || arg == "--quiet") {
            quiet = true;
            continue;
        }
        if (arg == "-p" || arg == "--port") {
            port = std::atoi(requireValue(i, arg).c_str());
            if (port <= 0 || port > 65535) port = 4000;
            continue;
        }
        if (arg == "--host") {
            host = requireValue(i, arg);
            continue;
        }
        if (!arg.empty() && arg[0] == '-') {
            std::cerr << red("error") << " unknown option " << arg << " (try --help)\n";
            return 1;
        }
        if (!commandSet && (arg == "build" || arg == "serve" || arg == "init" || arg == "studio")) {
            command = arg;
            commandSet = true;
            continue;
        }
        positional.push_back(arg);
    }

    if (listStyles) {
        printThemes();
        return 0;
    }

    if (command == "studio") return launchStudio();

    if (command == "init") {
        const std::string target = positional.empty() ? "." : positional[0];
        return commandInit(target, quiet, styleId, patternId);
    }

    BuildOptions options;
    options.drafts = drafts;
    options.minify = minify;
    options.checkLinks = checkLinks;
    options.verbose = !quiet;
    options.outputDir = outputOverride;
    options.style = styleId;
    options.pattern = patternId;
    options.paperMargin = paperMarginId;
    options.paperGrid = paperGrid;

    if (command == "serve") {
        return commandServe(source, options, host, port, watch, quiet);
    }
    return commandBuild(source, options, quiet, showFiles);
}
