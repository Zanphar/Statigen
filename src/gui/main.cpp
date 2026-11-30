// Statigen Studio - native Win32 front end for the Statigen engine.
#include <windows.h>
#include <gdiplus.h>
#include <objbase.h>
#include <shellapi.h>

#include <atomic>
#include <chrono>
#include <cwchar>
#include <fstream>
#include <string>
#include <thread>

#include "common.hpp"
#include "config.hpp"
#include "controller.hpp"
#include "draw.hpp"
#include "window.hpp"

using namespace sg;
using namespace sg::gui;
using namespace sg::ui;
using namespace Gdiplus;

namespace {

int runSelfTest(const std::wstring& rootWide) {
    const std::string root = narrow(rootWide);
    std::ofstream report(toPath(root) / "studio-selftest.log", std::ios::binary);
    int failures = 0;

    auto say = [&](const std::string& line) {
        report << line << "\n";
        report.flush();
    };
    auto check = [&](bool condition, const std::string& what) {
        say(std::string(condition ? "PASS  " : "FAIL  ") + what);
        if (!condition) ++failures;
    };

    say("Statigen Studio self-test");
    const std::string site = root + "/new-site";
    removeTree(toPath(site));

    Controller controller;
    std::string error;
    check(controller.createSite(site, error), "init: writes a starter site (" + error + ")");
    check(isRegularFile(toPath(site) / "statigen.toml"), "init: statigen.toml written");
    check(isRegularFile(toPath(site) / "templates" / "post.html"), "init: templates written");
    check(isRegularFile(toPath(site) / "static" / "style.css"), "init: stylesheet written");

    AppOptions options;
    options.source = site;
    options.minify = true;
    options.checkLinks = true;

    BuildOutcome outcome = controller.build(options);
    check(outcome.ok, "build: succeeds (" + outcome.error + ")");
    check(outcome.stats.pages >= 2, "build: pages = " + std::to_string(outcome.stats.pages));
    check(isRegularFile(toPath(outcome.outputDir) / "index.html"), "build: index.html written");
    check(isRegularFile(toPath(outcome.outputDir) / "feed.xml"), "build: feed.xml written");

    std::string copyrightValue;
    bool copyrightPresent = false;
    check(loadCopyrightSetting(site, copyrightValue, copyrightPresent, error) && copyrightPresent,
          "config: scaffold writes a copyright line");
    check(saveCopyrightSetting(site, "Custom &copy; footer", error), "config: copyright saved");
    check(loadCopyrightSetting(site, copyrightValue, copyrightPresent, error) && copyrightPresent &&
              copyrightValue == "Custom &copy; footer",
          "config: copyright round-trips");
    check(saveCopyrightSetting(site, "", error) &&
              loadCopyrightSetting(site, copyrightValue, copyrightPresent, error) &&
              !copyrightPresent,
          "config: blank copyright removes the key");

    options.drafts = true;
    check(controller.build(options).ok, "build: drafts option accepted");
    options.drafts = false;

    options.port = 4310;
    options.watch = false;
    std::atomic<int> listening{0};
    std::string serveError;
    const bool started = controller.startServe(
        options, [](LogLevel, const std::string&) {}, [&](int port) { listening = port; }, serveError);
    check(started, "serve: starts (" + serveError + ")");
    for (int i = 0; i < 160 && listening.load() == 0; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    check(listening.load() > 0, "serve: listening on port " + std::to_string(listening.load()));

    options.outputOverride = site + "/restarted-output";
    listening = 0;
    check(controller.restartServe(options, [](LogLevel, const std::string&) {},
                                  [&](int port) { listening = port; }, serveError),
          "serve: restarts with a new output folder (" + serveError + ")");
    for (int i = 0; i < 160 && listening.load() == 0; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    check(listening.load() > 0, "serve: listens again after restart");
    check(isRegularFile(toPath(options.outputOverride) / "index.html"),
          "serve: restart rebuilt into the new output folder");
    check(controller.servedOutputDir() == toUtf8(fs::absolute(toPath(options.outputOverride))),
          "serve: reports the restarted output folder");

    const std::string secondSite = root + "/second-site";
    removeTree(toPath(secondSite));
    check(controller.createSite(secondSite, error), "serve: creates a second site");
    options.source = secondSite;
    options.outputOverride.clear();
    listening = 0;
    check(controller.restartServe(options, [](LogLevel, const std::string&) {},
                                  [&](int port) { listening = port; }, serveError),
          "serve: restarts with a new source folder (" + serveError + ")");
    for (int i = 0; i < 160 && listening.load() == 0; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    check(listening.load() > 0, "serve: listens after the source change");
    check(isRegularFile(toPath(secondSite) / "build" / "index.html"),
          "serve: restart rebuilt the new source folder");

    controller.stopServe();
    check(!controller.serving(), "serve: stops cleanly");

    say(failures == 0 ? "SELFTEST OK" : "SELFTEST FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int showCommand) {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc >= 3 && std::wcscmp(argv[1], L"--self-test") == 0) {
        const std::wstring root = argv[2];
        LocalFree(argv);
        return runSelfTest(root);
    }
    if (argv) LocalFree(argv);

    SetProcessDPIAware();
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    GdiplusStartupInput input;
    ULONG_PTR token = 0;
    if (GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok) {
        MessageBoxW(nullptr, L"Could not initialise GDI+.", L"Statigen Studio", MB_ICONERROR);
        CoUninitialize();
        return 1;
    }

    int result = 0;
    {
        Window window(instance);
        if (!window.create(showCommand)) {
            MessageBoxW(nullptr, L"Could not create the application window.", L"Statigen Studio",
                        MB_ICONERROR);
            result = 1;
        } else {
            MSG message{};
            while (GetMessageW(&message, nullptr, 0, 0) > 0) {
                if (window.handleAccelerator(message)) continue;
                if (!IsDialogMessageW(window.hwnd(), &message)) {
                    TranslateMessage(&message);
                    DispatchMessageW(&message);
                }
            }
        }
    }

    GdiplusShutdown(token);
    CoUninitialize();
    return result;
}
