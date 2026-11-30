#include "common.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <unordered_set>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <sstream>
#include <system_error>

namespace sg {

// ---------------------------------------------------------------- filesystem
fs::path toPath(const std::string& utf8) {
#if defined(__cpp_char8_t)
    return fs::path(std::u8string(reinterpret_cast<const char8_t*>(utf8.data()), utf8.size()));
#else
    return fs::u8path(utf8);
#endif
}

std::string toUtf8(const fs::path& p) {
#if defined(__cpp_char8_t)
    const std::u8string u = p.u8string();
    return std::string(reinterpret_cast<const char*>(u.data()), u.size());
#else
    return p.u8string();
#endif
}

std::string readFile(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    if (!in) return {};
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

bool writeFile(const fs::path& p, std::string_view data) {
    std::error_code ec;
    if (p.has_parent_path()) fs::create_directories(p.parent_path(), ec);
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
    return static_cast<bool>(out);
}

bool writeFileIfChanged(const fs::path& p, std::string_view data) {
    if (isRegularFile(p) && fileSize(p) == data.size()) {
        const std::string existing = readFile(p);
        if (existing.size() == data.size() && std::memcmp(existing.data(), data.data(), data.size()) == 0)
            return false;
    }
    writeFile(p, data);
    return true;
}

bool pathExists(const fs::path& p) {
    std::error_code ec;
    return fs::exists(p, ec);
}

bool isDirectory(const fs::path& p) {
    std::error_code ec;
    return fs::is_directory(p, ec);
}

bool isRegularFile(const fs::path& p) {
    std::error_code ec;
    return fs::is_regular_file(p, ec);
}

std::uintmax_t fileSize(const fs::path& p) {
    std::error_code ec;
    const auto s = fs::file_size(p, ec);
    return ec ? 0 : s;
}

std::int64_t fileMtime(const fs::path& p) {
    std::error_code ec;
    const auto t = fs::last_write_time(p, ec);
    if (ec) return 0;
    return static_cast<std::int64_t>(t.time_since_epoch().count());
}

void removeTree(const fs::path& p) {
    std::error_code ec;
    fs::remove_all(p, ec);
}

void ensureDir(const fs::path& p) {
    std::error_code ec;
    fs::create_directories(p, ec);
}

std::vector<fs::path> listFilesRecursive(const fs::path& dir) {
    std::vector<fs::path> out;
    std::error_code ec;
    if (!fs::is_directory(dir, ec)) return out;
    for (fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end;
         it != end; it.increment(ec)) {
        if (ec) break;
        if (it->is_regular_file(ec)) out.push_back(it->path());
    }
    std::sort(out.begin(), out.end());
    return out;
}

// ------------------------------------------------------------------- strings
bool startsWith(std::string_view s, std::string_view prefix) {
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

bool endsWith(std::string_view s, std::string_view suffix) {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool contains(std::string_view s, std::string_view needle) {
    return s.find(needle) != std::string_view::npos;
}

bool iequals(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    return true;
}

std::string trimLeft(std::string_view s) {
    size_t i = 0;
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    return std::string(s.substr(i));
}

std::string trimRight(std::string_view s) {
    size_t e = s.size();
    while (e > 0 && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return std::string(s.substr(0, e));
}

std::string trim(std::string_view s) {
    size_t i = 0, e = s.size();
    while (i < e && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    while (e > i && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return std::string(s.substr(i, e - i));
}

std::string toLower(std::string_view s) {
    std::string r(s);
    for (char& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

std::string toUpper(std::string_view s) {
    std::string r(s);
    for (char& c : r) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return r;
}

std::string replaceAll(std::string s, std::string_view from, std::string_view to) {
    if (from.empty()) return s;
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::string::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
    return s;
}

std::vector<std::string> split(std::string_view s, char sep) {
    std::vector<std::string> out;
    size_t start = 0;
    for (size_t i = 0; i <= s.size(); ++i) {
        if (i == s.size() || s[i] == sep) {
            out.emplace_back(s.substr(start, i - start));
            start = i + 1;
        }
    }
    return out;
}

std::vector<std::string> splitWhitespace(std::string_view s) {
    std::vector<std::string> out;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
        size_t start = i;
        while (i < s.size() && !std::isspace(static_cast<unsigned char>(s[i]))) ++i;
        if (i > start) out.emplace_back(s.substr(start, i - start));
    }
    return out;
}

std::vector<std::string> splitLines(std::string_view s) {
    std::vector<std::string> out;
    size_t start = 0;
    for (size_t i = 0; i <= s.size(); ++i) {
        if (i == s.size() || s[i] == '\n') {
            size_t end = i;
            if (end > start && s[end - 1] == '\r') --end;
            out.emplace_back(s.substr(start, end - start));
            start = i + 1;
        }
    }
    if (!out.empty() && out.back().empty() && !s.empty() && s.back() == '\n') out.pop_back();
    return out;
}

std::string join(const std::vector<std::string>& parts, std::string_view sep) {
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i) out += sep;
        out += parts[i];
    }
    return out;
}

std::string htmlEscape(std::string_view s) {
    std::string out;
    out.reserve(s.size() + 16);
    for (char c : s) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&#39;"; break;
            default: out += c;
        }
    }
    return out;
}

std::string xmlEscape(std::string_view s) {
    std::string out;
    out.reserve(s.size() + 16);
    for (char c : s) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&apos;"; break;
            default: out += c;
        }
    }
    return out;
}

std::string urlEncode(std::string_view s) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' ||
            c == '_' || c == '.' || c == '~' || c == '/') {
            out += static_cast<char>(c);
        } else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 15];
        }
    }
    return out;
}

std::string slugify(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    bool dash = false;
    for (unsigned char c : s) {
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            out += static_cast<char>(c);
            dash = false;
        } else if (c >= 0x80) {
            // Keep UTF-8 bytes: browsers percent-encode them for us.
            out += static_cast<char>(c);
            dash = false;
        } else if (c >= 'A' && c <= 'Z') {
            out += static_cast<char>(c - 'A' + 'a');
            dash = false;
        } else if (!out.empty() && !dash) {
            out += '-';
            dash = true;
        }
    }
    while (!out.empty() && out.back() == '-') out.pop_back();
    return out;
}

std::string stripTags(std::string_view html) {
    std::string out;
    out.reserve(html.size());
    bool inTag = false;
    for (size_t i = 0; i < html.size(); ++i) {
        const char c = html[i];
        if (!inTag && c == '<') {
            // Treat "< 5" style comparisons as text.
            const char next = (i + 1 < html.size()) ? html[i + 1] : '\0';
            if (next == '/' || next == '!' || next == '?' || std::isalpha(static_cast<unsigned char>(next))) {
                inTag = true;
                continue;
            }
        }
        if (inTag) {
            if (c == '>') inTag = false;
            continue;
        }
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            if (!out.empty() && out.back() != ' ') out += ' ';
        } else {
            out += c;
        }
    }
    return trim(out);
}

std::string decodeEntities(std::string_view text) {
    struct Ent { const char* name; const char* value; };
    static const Ent ents[] = {
        {"&amp;", "&"},   {"&lt;", "<"},     {"&gt;", ">"},    {"&quot;", "\""},
        {"&#39;", "'"},   {"&apos;", "'"},   {"&nbsp;", " "},  {"&mdash;", "-"},
        {"&ndash;", "-"}, {"&hellip;", "..."}, {"&rsquo;", "'"}, {"&lsquo;", "'"},
        {"&ldquo;", "\""}, {"&rdquo;", "\""}, {"&middot;", "*"}, {"&copy;", "(c)"},
    };
    std::string s(text);
    for (const auto& e : ents) s = replaceAll(s, e.name, e.value);
    return s;
}

std::string collapseWhitespace(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    bool space = false;
    for (char c : s) {
        if (std::isspace(static_cast<unsigned char>(c))) {
            space = true;
        } else {
            if (space && !out.empty()) out += ' ';
            space = false;
            out += c;
        }
    }
    return out;
}

std::string minifyHtml(std::string_view html) {
    static const std::unordered_set<std::string> kBlockTags = {
        "html",   "head",   "body",   "p",      "div",    "ul",     "ol",      "li",
        "table",  "thead",  "tbody",  "tfoot",  "tr",     "td",     "th",      "pre",
        "section", "article", "header", "footer", "nav",    "main",   "aside",   "figure",
        "figcaption", "blockquote", "h1", "h2",     "h3",     "h4",     "h5",      "h6",
        "hr",     "br",     "form",   "script", "style",  "title",  "meta",    "link",
        "dl",     "dt",     "dd",     "details", "summary", "iframe", "video",  "audio",
        "canvas", "svg",    "template", "fieldset", "address", "picture",
    };
    std::string out;
    out.reserve(html.size());
    bool raw = false;  // inside <pre>/<code>/<script>/<style>/<textarea>
    bool lastWasBlockTag = false;
    size_t i = 0;
    const size_t n = html.size();
    while (i < n) {
        if (html.compare(i, 4, "<!--") == 0) {
            const size_t end = html.find("-->", i + 4);
            if (end != std::string_view::npos) {
                i = end + 3;
                continue;
            }
        }
        if (html[i] == '<') {
            const size_t end = html.find('>', i);
            if (end != std::string_view::npos) {
                const std::string_view tag = html.substr(i, end - i + 1);
                std::string name;
                size_t k = 1;
                if (k < tag.size() && tag[k] == '/') ++k;
                while (k < tag.size() && (std::isalnum(static_cast<unsigned char>(tag[k])) || tag[k] == '-')) {
                    name += static_cast<char>(std::tolower(static_cast<unsigned char>(tag[k])));
                    ++k;
                }
                const bool closing = tag.size() > 1 && tag[1] == '/';
                if (!closing && (name == "pre" || name == "code" || name == "script" || name == "style" ||
                                 name == "textarea")) {
                    raw = true;
                } else if (closing && (name == "pre" || name == "code" || name == "script" || name == "style" ||
                                       name == "textarea")) {
                    raw = false;
                }
                lastWasBlockTag = kBlockTags.count(name) != 0;
                out.append(html.substr(i, end - i + 1));
                i = end + 1;
                continue;
            }
        }
        if (raw) {
            out += html[i++];
            continue;
        }
        if (std::isspace(static_cast<unsigned char>(html[i]))) {
            size_t j = i;
            while (j < n && std::isspace(static_cast<unsigned char>(html[j]))) ++j;
            const bool hadNewline = html.substr(i, j - i).find('\n') != std::string_view::npos;
            // Drop formatting whitespace between block elements.
            if (hadNewline && lastWasBlockTag && j < n && html[j] == '<') {
                i = j;
                continue;
            }
            out += ' ';
            i = j;
            continue;
        }
        lastWasBlockTag = false;
        out += html[i++];
    }
    return out;
}

std::string prettyHtml(std::string_view html) {
    static const std::unordered_set<std::string> kBlockTags = {
        "html",      "head",    "body",     "p",       "div",     "ul",      "ol",
        "li",        "table",   "thead",    "tbody",   "tfoot",   "tr",      "td",
        "th",        "section", "article",  "header",  "footer",  "nav",     "main",
        "aside",     "figure",  "figcaption", "blockquote", "h1",  "h2",      "h3",
        "h4",        "h5",      "h6",       "form",    "fieldset", "dl",     "dt",
        "dd",        "details", "summary",  "address", "template", "picture", "video",
        "audio",     "canvas",  "iframe",   "svg",     "title",   "option",  "select",
        "optgroup",  "colgroup", "caption", "legend",  "menu",    "datalist", "map",
    };
    static const std::unordered_set<std::string> kRawTags = {"pre", "script", "style",
                                                              "textarea"};

    if (html.empty()) return std::string();

    std::string out;
    out.reserve(html.size() + html.size() / 3);
    int indent = 0;
    bool lineHasText = false;

    auto newline = [&]() {
        if (!lineHasText) return;
        while (!out.empty() && out.back() == ' ') out.pop_back();
        out += '\n';
        lineHasText = false;
    };
    auto write = [&](std::string_view text) {
        if (text.empty()) return;
        if (!lineHasText) out.append(static_cast<size_t>(indent) * 2, ' ');
        out.append(text);
        lineHasText = true;
    };

    size_t i = 0;
    const size_t n = html.size();
    while (i < n) {
        if (html.compare(i, 4, "<!--") == 0) {
            const size_t end = html.find("-->", i + 4);
            const size_t stop = end == std::string_view::npos ? n : end + 3;
            newline();
            write(html.substr(i, stop - i));
            newline();
            i = stop;
            continue;
        }
        if (html[i] == '<') {
            const char next = i + 1 < n ? html[i + 1] : '\0';
            if (next == '/' || next == '!' || next == '?' ||
                std::isalpha(static_cast<unsigned char>(next))) {
                // Find the tag end, ignoring a '>' inside a quoted attribute value.
                size_t j = i + 1;
                char quote = 0;
                while (j < n) {
                    const char c = html[j];
                    if (quote != 0) {
                        if (c == quote) quote = 0;
                    } else if (c == '"' || c == '\'') {
                        quote = c;
                    } else if (c == '>') {
                        break;
                    }
                    ++j;
                }
                if (j >= n) {
                    write(html.substr(i));
                    break;
                }
                const std::string_view tag = html.substr(i, j - i + 1);
                std::string name;
                size_t k = next == '/' ? 2 : 1;
                while (k < tag.size() &&
                       (std::isalnum(static_cast<unsigned char>(tag[k])) || tag[k] == '-' ||
                        tag[k] == ':')) {
                    name += static_cast<char>(std::tolower(static_cast<unsigned char>(tag[k])));
                    ++k;
                }
                const bool closing = next == '/';
                const bool selfClosed = tag.size() > 2 && tag[tag.size() - 2] == '/';
                const bool block = kBlockTags.count(name) != 0;
                const bool rawTag = kRawTags.count(name) != 0;

                if (!closing && rawTag) {
                    // Copy the body untouched: its whitespace is visible.
                    newline();
                    write(tag);
                    out += '\n';
                    lineHasText = false;
                    const std::string closingTag = "</" + name;
                    const std::string lower = toLower(std::string(html.substr(i + tag.size())));
                    const size_t offset = lower.find(closingTag);
                    const size_t closeAt =
                        offset == std::string::npos ? n : i + tag.size() + offset;
                    if (closeAt > i + tag.size()) {
                        out.append(html.substr(i + tag.size(), closeAt - (i + tag.size())));
                    }
                    if (!out.empty() && out.back() != '\n') out += '\n';
                    i = closeAt;
                    continue;
                }
                if (closing && (block || rawTag)) {
                    if (block && indent > 0) --indent;
                    if (!lineHasText) newline();
                    write(tag);
                    newline();
                } else if (!closing && block && !selfClosed) {
                    // Children open on their own lines; text simply follows the tag.
                    newline();
                    write(tag);
                    ++indent;
                } else {
                    write(tag);
                }
                i = j + 1;
                continue;
            }
        }

        // Text run up to the next tag.
        size_t j = i;
        while (j < n && html[j] != '<') ++j;
        const std::string_view run = html.substr(i, j - i);
        size_t p = 0;
        while (true) {
            const size_t nl = run.find('\n', p);
            const std::string_view piece = run.substr(p, nl == std::string_view::npos
                                                             ? std::string_view::npos
                                                             : nl - p);
            std::string text;
            for (const char c : piece) {
                if (c == ' ' || c == '\t' || c == '\r' || c == '\v' || c == '\f') {
                    if (!text.empty() && text.back() != ' ') text += ' ';
                } else {
                    text += c;
                }
            }
            while (!text.empty() && text.back() == ' ') text.pop_back();
            const bool leadingSpace =
                !piece.empty() && std::isspace(static_cast<unsigned char>(piece.front()));
            const bool trailingSpace =
                !piece.empty() && std::isspace(static_cast<unsigned char>(piece.back()));
            if (!text.empty()) {
                if (leadingSpace && lineHasText && out.back() != ' ') out += ' ';
                write(text);
                if (trailingSpace) out += ' ';
            } else if (leadingSpace && lineHasText && out.back() != ' ') {
                out += ' ';
            }
            if (nl == std::string_view::npos) break;
            newline();
            p = nl + 1;
        }
        i = j;
    }

    newline();
    while (out.size() > 1 && out.back() == '\n' && out[out.size() - 2] == '\n') out.pop_back();
    if (out.empty() || out.back() != '\n') out += '\n';
    return out;
}

// --------------------------------------------------------------------- dates
namespace {
int toInt(std::string_view s) { return std::atoi(std::string(s).c_str()); }
}  // namespace

DateTime parseDate(std::string_view text) {
    DateTime dt;
    std::string t = trim(text);
    if (t.size() < 4) return dt;
    // Accept 2026-01-05, 2026/01/05, 2026-01-05T09:30:00Z, 2026-01-05 09:30
    std::string num;
    std::vector<int> parts;
    for (size_t i = 0; i < t.size(); ++i) {
        const char c = t[i];
        if (std::isdigit(static_cast<unsigned char>(c))) {
            num += c;
        } else if (c == '-' || c == '/' || c == ':' || c == 'T' || c == 't' || c == ' ') {
            if (!num.empty()) {
                parts.push_back(toInt(num));
                num.clear();
            }
            if (parts.size() >= 6) break;
        } else {
            break;
        }
    }
    if (!num.empty() && parts.size() < 6) parts.push_back(toInt(num));
    if (parts.size() < 3) return dt;
    dt.year = parts[0];
    dt.month = parts[1];
    dt.day = parts[2];
    if (parts.size() > 3) dt.hour = parts[3];
    if (parts.size() > 4) dt.minute = parts[4];
    if (parts.size() > 5) dt.second = parts[5];
    if (dt.year < 1000 || dt.year > 9999) return dt;
    if (dt.month < 1 || dt.month > 12) return dt;
    static const int dim[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int maxDay = dim[dt.month - 1];
    const bool leap = (dt.year % 4 == 0 && dt.year % 100 != 0) || dt.year % 400 == 0;
    if (dt.month == 2 && leap) maxDay = 29;
    if (dt.day < 1 || dt.day > maxDay) return dt;
    if (dt.hour > 23 || dt.minute > 59 || dt.second > 60) return dt;
    dt.valid = true;
    return dt;
}

std::string padNumber(int value, int width) {
    std::string s = std::to_string(value < 0 ? -value : value);
    while (static_cast<int>(s.size()) < width) s.insert(s.begin(), '0');
    return s;
}

std::string formatDate(const DateTime& dt, std::string_view format) {
    if (!dt.valid) return {};
    if (format.find('%') != std::string_view::npos) {
        std::tm tm{};
        tm.tm_year = dt.year - 1900;
        tm.tm_mon = dt.month - 1;
        tm.tm_mday = dt.day;
        tm.tm_hour = dt.hour;
        tm.tm_min = dt.minute;
        tm.tm_sec = dt.second;
        std::array<char, 256> buf{};
        const std::string fmt(format);
        const size_t written = std::strftime(buf.data(), buf.size(), fmt.c_str(), &tm);
        return std::string(buf.data(), written);
    }

    static const char* kMonths[] = {"January", "February", "March",     "April",   "May",      "June",
                                    "July",    "August",   "September", "October", "November", "December"};
    static const char* kDays[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};

    // Day of week (Sakamoto).
    static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    int y = dt.year;
    if (dt.month < 3) --y;
    const int dow = (y + y / 4 - y / 100 + y / 400 + t[dt.month - 1] + dt.day) % 7;

    struct Tok { const char* token; std::string value; };
    const std::string mname = kMonths[dt.month - 1];
    const std::string dname = kDays[dow];
    const std::string ampm = dt.hour < 12 ? "AM" : "PM";
    const int hour12 = (dt.hour % 12 == 0) ? 12 : dt.hour % 12;
    const std::vector<Tok> toks = {
        {"YYYY", padNumber(dt.year, 4)},
        {"YY", padNumber(dt.year % 100, 2)},
        {"MMMM", mname},
        {"MMM", mname.substr(0, 3)},
        {"MM", padNumber(dt.month, 2)},
        {"M", std::to_string(dt.month)},
        {"DD", padNumber(dt.day, 2)},
        {"D", std::to_string(dt.day)},
        {"EEEE", dname},
        {"EEE", dname.substr(0, 3)},
        {"HH", padNumber(dt.hour, 2)},
        {"H", std::to_string(dt.hour)},
        {"hh", padNumber(hour12, 2)},
        {"mm", padNumber(dt.minute, 2)},
        {"ss", padNumber(dt.second, 2)},
        {"A", ampm},
        {"a", toLower(ampm)},
    };

    std::string out;
    for (size_t i = 0; i < format.size();) {
        bool matched = false;
        for (const auto& tok : toks) {
            const size_t len = std::strlen(tok.token);
            if (format.compare(i, len, tok.token) == 0) {
                out += tok.value;
                i += len;
                matched = true;
                break;
            }
        }
        if (!matched) out += format[i++];
    }
    return out;
}

std::string dateISO(const DateTime& dt) {
    if (!dt.valid) return {};
    return padNumber(dt.year, 4) + "-" + padNumber(dt.month, 2) + "-" + padNumber(dt.day, 2) + "T" +
           padNumber(dt.hour, 2) + ":" + padNumber(dt.minute, 2) + ":" + padNumber(dt.second, 2) + "Z";
}

std::string dateDay(const DateTime& dt) {
    if (!dt.valid) return {};
    return padNumber(dt.year, 4) + "-" + padNumber(dt.month, 2) + "-" + padNumber(dt.day, 2);
}

std::int64_t toUnixSeconds(const DateTime& dt) {
    if (!dt.valid) return 0;
    std::tm tm{};
    tm.tm_year = dt.year - 1900;
    tm.tm_mon = dt.month - 1;
    tm.tm_mday = dt.day;
    tm.tm_hour = dt.hour;
    tm.tm_min = dt.minute;
    tm.tm_sec = dt.second;
#if defined(_WIN32)
    return static_cast<std::int64_t>(_mkgmtime(&tm));
#else
    return static_cast<std::int64_t>(timegm(&tm));
#endif
}

std::string nowISO() {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
#if defined(_WIN32)
    gmtime_s(&tm, &t);
#else
    gmtime_r(&t, &tm);
#endif
    DateTime dt;
    dt.year = tm.tm_year + 1900;
    dt.month = tm.tm_mon + 1;
    dt.day = tm.tm_mday;
    dt.hour = tm.tm_hour;
    dt.minute = tm.tm_min;
    dt.second = tm.tm_sec;
    dt.valid = true;
    return dateISO(dt);
}

std::int64_t nowMillis() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

}  // namespace sg
