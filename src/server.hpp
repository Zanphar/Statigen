// Development HTTP server with live reload and file watching.
#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <vector>

namespace sg {

struct ServeOptions {
    std::string outputDir;
    std::string host = "127.0.0.1";
    int port = 4000;
    bool watch = true;
    std::vector<std::string> watchDirs;   // absolute directories to poll
    std::vector<std::string> watchFiles;  // extra files (e.g. the config)

    // Optional hooks for embedding the server in a host application.
    std::atomic<bool>* stop = nullptr;       // polled while serving
    // Set by the host to rebuild without a watched file changing (for example
    // after a theme switch in a front end). Cleared when the rebuild starts.
    std::atomic<bool>* refresh = nullptr;
    std::function<void(const std::string&)> log = nullptr;
    std::function<void(int)> onListening = nullptr;  // receives the bound port
};

// Blocks until the process is terminated or `stop` is set. `rebuild` is called
// when watched files change and should re-render the site; it returns an error
// message or an empty string on success.
int serveSite(const ServeOptions& options, const std::function<std::string()>& rebuild);

}  // namespace sg
