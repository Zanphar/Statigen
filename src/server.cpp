#include "server.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <ctime>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <thread>

#include "common.hpp"

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
using socket_t = SOCKET;
#define SG_INVALID_SOCKET INVALID_SOCKET
#define sg_close_socket closesocket
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
using socket_t = int;
#define SG_INVALID_SOCKET (-1)
#define sg_close_socket close
#endif

namespace sg {
namespace {

const char* contentTypeFor(const std::string& path) {
    const size_t dot = path.find_last_of('.');
    const std::string ext = (dot == std::string::npos) ? std::string() : toLower(path.substr(dot + 1));
    static const std::map<std::string, const char*> types = {
        {"html", "text/html; charset=utf-8"},
        {"htm", "text/html; charset=utf-8"},
        {"css", "text/css; charset=utf-8"},
        {"js", "text/javascript; charset=utf-8"},
        {"mjs", "text/javascript; charset=utf-8"},
        {"json", "application/json; charset=utf-8"},
        {"xml", "application/xml; charset=utf-8"},
        {"txt", "text/plain; charset=utf-8"},
        {"svg", "image/svg+xml"},
        {"png", "image/png"},
        {"jpg", "image/jpeg"},
        {"jpeg", "image/jpeg"},
        {"gif", "image/gif"},
        {"webp", "image/webp"},
        {"avif", "image/avif"},
        {"ico", "image/x-icon"},
        {"woff", "font/woff"},
        {"woff2", "font/woff2"},
        {"ttf", "font/ttf"},
        {"otf", "font/otf"},
        {"pdf", "application/pdf"},
        {"mp4", "video/mp4"},
        {"webm", "video/webm"},
        {"wasm", "application/wasm"},
        {"map", "application/json"},
        {"md", "text/markdown; charset=utf-8"},
    };
    const auto it = types.find(ext);
    return it == types.end() ? "application/octet-stream" : it->second;
}

const char* kLiveScript = R"LIVE(<script data-statigen="live-reload">
(function(){
  var current = %REV%;
  function poll(){
    fetch('/__statigen/live', {cache:'no-store'})
      .then(function(r){ return r.json(); })
      .then(function(s){ if (s.revision !== current) { location.reload(); } })
      .catch(function(){});
  }
  setInterval(poll, 700);
})();
</script>)LIVE";

std::string injectLiveReload(const std::string& html, long long revision) {
    std::string script = kLiveScript;
    script = replaceAll(script, "%REV%", std::to_string(revision));
    const size_t body = html.rfind("</body>");
    if (body == std::string::npos) return html + script;
    std::string out = html;
    out.insert(body, script);
    return out;
}

bool sendAll(socket_t sock, const std::string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        const int n = static_cast<int>(send(sock, data.data() + sent, static_cast<int>(data.size() - sent), 0));
        if (n <= 0) return false;
        sent += static_cast<size_t>(n);
    }
    return true;
}

std::string readRequest(socket_t sock) {
    std::string request;
    char buffer[4096];
    while (request.size() < 16384) {
        const int n = recv(sock, buffer, sizeof(buffer), 0);
        if (n <= 0) break;
        request.append(buffer, static_cast<size_t>(n));
        if (request.find("\r\n\r\n") != std::string::npos) break;
    }
    return request;
}

struct Snapshot {
    std::map<std::string, std::pair<std::uintmax_t, std::int64_t>> entries;
};

Snapshot takeSnapshot(const std::vector<std::string>& dirs, const std::vector<std::string>& files) {
    Snapshot snap;
    for (const auto& dir : dirs) {
        for (const auto& file : listFilesRecursive(toPath(dir))) {
            snap.entries[toUtf8(file)] = {fileSize(file), fileMtime(file)};
        }
    }
    for (const auto& file : files) {
        const fs::path p = toPath(file);
        if (isRegularFile(p)) snap.entries[file] = {fileSize(p), fileMtime(p)};
    }
    return snap;
}

bool snapshotChanged(const Snapshot& a, const Snapshot& b) {
    if (a.entries.size() != b.entries.size()) return true;
    for (auto it = a.entries.begin(), jt = b.entries.begin(); it != a.entries.end(); ++it, ++jt) {
        if (it->first != jt->first) return true;
        if (it->second != jt->second) return true;
    }
    return false;
}

}  // namespace

int serveSite(const ServeOptions& options, const std::function<std::string()>& rebuild) {
#if defined(_WIN32)
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "failed to initialize winsock\n";
        return 1;
    }
#endif

    socket_t listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener == SG_INVALID_SOCKET) {
        std::cerr << "failed to create socket\n";
        return 1;
    }
    int yes = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes), sizeof(yes));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<unsigned short>(options.port));
    if (inet_pton(AF_INET, options.host.c_str(), &address.sin_addr) != 1) {
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    }

    int boundPort = options.port;
    bool bound = false;
    for (int attempt = 0; attempt < 20; ++attempt) {
        address.sin_port = htons(static_cast<unsigned short>(boundPort));
        if (bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0) {
            bound = true;
            break;
        }
        ++boundPort;
    }
    if (!bound) {
        std::cerr << "could not bind to " << options.host << ":" << options.port << "\n";
        sg_close_socket(listener);
        return 1;
    }
    if (listen(listener, 64) != 0) {
        std::cerr << "failed to listen\n";
        sg_close_socket(listener);
        return 1;
    }

    auto emit = [&](const std::string& line) {
        if (options.log) {
            options.log(line);
        } else {
            std::cout << line;
            std::cout.flush();
        }
    };

    emit("\n  Serving " + options.outputDir + "\n");
    emit("  http://" + options.host + ":" + std::to_string(boundPort) + "/\n");
    if (options.watch) emit("  Watching for changes. Press Ctrl+C to stop.\n\n");
    if (options.onListening) options.onListening(boundPort);

    const fs::path outputDir = toPath(options.outputDir);
    long long revision = 1;
    Snapshot snapshot = takeSnapshot(options.watchDirs, options.watchFiles);
    long long lastCheck = nowMillis();

    auto runRebuild = [&](const std::string& reason) {
        emit("  " + reason + ", rebuilding...\n");
        const std::string error = rebuild();
        if (!error.empty()) {
            emit("  build failed: " + error + "\n");
        } else {
            emit("  rebuilt\n");
        }
        ++revision;
        snapshot = takeSnapshot(options.watchDirs, options.watchFiles);
    };

    for (;;) {
        if (options.stop && options.stop->load()) break;
        if (options.refresh && options.refresh->exchange(false)) {
            runRebuild("theme changed");
        }
        fd_set readSet;
        FD_ZERO(&readSet);
        FD_SET(listener, &readSet);
        timeval timeout{};
        timeout.tv_sec = 0;
        timeout.tv_usec = 200000;

        const int ready = select(static_cast<int>(listener) + 1, &readSet, nullptr, nullptr, &timeout);
        if (ready > 0 && FD_ISSET(listener, &readSet)) {
            sockaddr_in clientAddress{};
#if defined(_WIN32)
            int clientLength = sizeof(clientAddress);
#else
            socklen_t clientLength = sizeof(clientAddress);
#endif
            socket_t client = accept(listener, reinterpret_cast<sockaddr*>(&clientAddress), &clientLength);
            if (client != SG_INVALID_SOCKET) {
                const std::string request = readRequest(client);
                std::istringstream stream(request);
                std::string method, target, protocol;
                stream >> method >> target >> protocol;

                if (method != "GET" && method != "HEAD") {
                    const std::string body = "Method not allowed";
                    std::string response = "HTTP/1.1 405 Method Not Allowed\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: " +
                                           std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
                    sendAll(client, response);
                    sg_close_socket(client);
                    continue;
                }

                std::string path = target;
                const size_t query = path.find_first_of("?#");
                if (query != std::string::npos) path = path.substr(0, query);

                if (path == "/__statigen/live") {
                    const std::string body = "{\"revision\":" + std::to_string(revision) + "}";
                    std::string response = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nCache-Control: no-store\r\n";
                    response += "Content-Length: " + std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
                    sendAll(client, response);
                    emit("  live poll -> 200\n");
                    sg_close_socket(client);
                    continue;
                }

                std::string relative = path;
                while (!relative.empty() && relative.front() == '/') relative.erase(relative.begin());
                bool forbidden = relative.find("..") != std::string::npos;
                if (!forbidden) {
                    fs::path file = outputDir / toPath(relative);
                    if (relative.empty() || relative.back() == '/') file /= "index.html";
                    if (!isRegularFile(file) && file.extension().empty()) {
                        const fs::path asDir = file / "index.html";
                        if (isRegularFile(asDir)) file = asDir;
                    }
                    if (!isRegularFile(file)) {
                        const fs::path withHtml = toPath(toUtf8(file) + ".html");
                        if (isRegularFile(withHtml)) file = withHtml;
                    }

                    if (isRegularFile(file)) {
                        std::string body = readFile(file);
                        const std::string ext = toLower(toUtf8(file.extension()));
                        const bool isHtml = (ext == ".html" || ext == ".htm");
                        if (isHtml) body = injectLiveReload(body, revision);
                        std::string response = "HTTP/1.1 200 OK\r\nContent-Type: ";
                        // Derive the type from the file that was resolved, not the URL:
                        // "/" and "/about/" have no extension but serve real HTML.
                        response += contentTypeFor(toUtf8(file.filename()));
                        response += "\r\nCache-Control: no-store\r\nContent-Length: " + std::to_string(body.size());
                        response += "\r\nConnection: close\r\n";
                        if (isHtml) response += "Access-Control-Allow-Origin: *\r\n";
                        response += "\r\n";
                        if (method == "GET") response += body;
                        sendAll(client, response);
                        emit("  200 " + path + "\n");
                        sg_close_socket(client);
                        continue;
                    }
                }

                const fs::path notFound = outputDir / "404.html";
                std::string body = isRegularFile(notFound) ? readFile(notFound)
                                                          : "<!doctype html><title>404</title><h1>404 Not Found</h1>";
                if (isRegularFile(notFound)) body = injectLiveReload(body, revision);
                std::string response = "HTTP/1.1 404 Not Found\r\nContent-Type: text/html; charset=utf-8\r\n";
                response += "Content-Length: " + std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n";
                if (method == "GET") response += body;
                sendAll(client, response);
                emit("  404 " + path + "\n");
                sg_close_socket(client);
            }
        }

        if (options.watch) {
            const long long now = nowMillis();
            if (now - lastCheck > 400) {
                lastCheck = now;
                Snapshot next = takeSnapshot(options.watchDirs, options.watchFiles);
                if (snapshotChanged(snapshot, next)) {
                    snapshot = std::move(next);
                    std::this_thread::sleep_for(std::chrono::milliseconds(80));
                    runRebuild("change detected");
                }
            }
        }
    }

    emit("  server stopped\n");
    sg_close_socket(listener);
    return 0;
}

}  // namespace sg
