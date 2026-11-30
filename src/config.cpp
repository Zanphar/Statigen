#include "config.hpp"

#include <cctype>
#include <cstdlib>
#include <string>

#include "common.hpp"

namespace sg {
namespace {

std::string unescapeQuoted(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            const char n = s[i + 1];
            switch (n) {
                case 'n': out += '\n'; break;
                case 't': out += '\t'; break;
                case 'r': out += '\r'; break;
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                default: out += n;
            }
            ++i;
            continue;
        }
        out += s[i];
    }
    return out;
}

bool looksNumeric(const std::string& s) {
    if (s.empty()) return false;
    size_t i = 0;
    if (s[i] == '-' || s[i] == '+') ++i;
    bool digit = false, dot = false;
    for (; i < s.size(); ++i) {
        if (std::isdigit(static_cast<unsigned char>(s[i]))) {
            digit = true;
        } else if (s[i] == '.' && !dot) {
            dot = true;
        } else {
            return false;
        }
    }
    return digit;
}

std::vector<std::string> splitTopLevel(const std::string& s, char sep) {
    std::vector<std::string> out;
    std::string cur;
    char quote = 0;
    int depth = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (quote) {
            cur += c;
            if (c == quote) quote = 0;
            continue;
        }
        if (c == '"' || c == '\'') {
            quote = c;
            cur += c;
            continue;
        }
        if (c == '[' || c == '{' || c == '(') ++depth;
        if (c == ']' || c == '}' || c == ')') --depth;
        if (c == sep && depth == 0) {
            out.push_back(cur);
            cur.clear();
            continue;
        }
        cur += c;
    }
    if (!trim(cur).empty()) out.push_back(cur);
    return out;
}

Value parseScalar(const std::string& raw) {
    const std::string s = trim(raw);
    if (s.empty()) return Value("");
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') return Value(unescapeQuoted(s.substr(1, s.size() - 2)));
    if (s.size() >= 2 && s.front() == '\'' && s.back() == '\'') return Value(s.substr(1, s.size() - 2));
    if (s.size() >= 2 && s.front() == '[' && s.back() == ']') {
        Value arr = Value::array();
        const std::string inner = trim(s.substr(1, s.size() - 2));
        if (!inner.empty()) {
            for (const auto& part : splitTopLevel(inner, ',')) {
                if (!trim(part).empty()) arr.push(parseScalar(part));
            }
        }
        return arr;
    }
    if (s == "true" || s == "True" || s == "TRUE" || s == "yes" || s == "on") return Value(true);
    if (s == "false" || s == "False" || s == "FALSE" || s == "no" || s == "off") return Value(false);
    if (s == "null" || s == "Null" || s == "NULL" || s == "~" || s == "none") return Value();
    if (looksNumeric(s)) {
        if (s.find('.') == std::string::npos) return Value(static_cast<long long>(std::atoll(s.c_str())));
        return Value(static_cast<double>(std::atof(s.c_str())));
    }
    return Value(s);
}

// Strips a trailing `# comment` that is outside of quotes.
std::string stripComment(const std::string& line) {
    char quote = 0;
    for (size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (quote) {
            if (c == '\\') {
                ++i;
                continue;
            }
            if (c == quote) quote = 0;
            continue;
        }
        if (c == '"' || c == '\'') {
            quote = c;
            continue;
        }
        if (c == '#' && (i == 0 || std::isspace(static_cast<unsigned char>(line[i - 1])))) {
            return line.substr(0, i);
        }
    }
    return line;
}

size_t findSeparator(const std::string& line, char sep) {
    char quote = 0;
    for (size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (quote) {
            if (c == '\\') {
                ++i;
                continue;
            }
            if (c == quote) quote = 0;
            continue;
        }
        if (c == '"' || c == '\'') {
            quote = c;
            continue;
        }
        if (c == sep) return i;
    }
    return std::string::npos;
}

std::string unquoteKey(std::string key) {
    key = trim(key);
    if (key.size() >= 2 && ((key.front() == '"' && key.back() == '"') || (key.front() == '\'' && key.back() == '\'')))
        key = key.substr(1, key.size() - 2);
    return key;
}

Value* ensureObjectPath(Value& root, const std::string& path) {
    Value* cur = &root;
    for (const auto& partRaw : split(path, '.')) {
        const std::string part = trim(partRaw);
        if (part.empty()) continue;
        Value* next = cur->get(part);
        if (!next) {
            cur->set(part, Value::object());
            next = cur->get(part);
        }
        if (!next->isObject()) {
            *next = Value::object();
        }
        cur = next;
    }
    return cur;
}

fs::path findConfigFile(const fs::path& root) {
    const char* candidates[] = {"statigen.toml", "site.toml", "config.toml", "statigen.yaml", "statigen.yml"};
    for (const char* name : candidates) {
        const fs::path p = root / name;
        if (isRegularFile(p)) return p;
    }
    return {};
}

std::string tomlString(const std::string& value) {
    std::string out = "\"";
    for (char c : value) {
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '"': out += "\\\""; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out += c;
        }
    }
    out += '"';
    return out;
}

}  // namespace

Value parseDataBlock(const std::string& text, char sep, std::vector<std::string>& errors) {
    Value root = Value::object();
    Value* current = &root;
    const std::vector<std::string> lines = splitLines(text);

    for (size_t i = 0; i < lines.size(); ++i) {
        const std::string cleaned = stripComment(lines[i]);
        const std::string t = trim(cleaned);
        if (t.empty()) continue;

        if (sep == '=' && t.front() == '[' && t.back() == ']') {
            const std::string section = trim(t.substr(1, t.size() - 2));
            if (!section.empty()) current = ensureObjectPath(root, section);
            continue;
        }

        const size_t pos = findSeparator(cleaned, sep);
        if (pos == std::string::npos) {
            errors.push_back("line " + std::to_string(i + 1) + ": expected `" + std::string(1, sep) + "`");
            continue;
        }
        const std::string key = unquoteKey(cleaned.substr(0, pos));
        if (key.empty()) {
            errors.push_back("line " + std::to_string(i + 1) + ": empty key");
            continue;
        }
        std::string rawValue = trim(cleaned.substr(pos + 1));

        if (rawValue.empty()) {
            // Block list or nested mapping (indented `key: value` lines).
            Value list = Value::array();
            Value nested = Value::object();
            bool sawList = false, sawNested = false;
            size_t j = i + 1;
            while (j < lines.size()) {
                const std::string look = stripComment(lines[j]);
                const std::string lt = trim(look);
                if (lt.empty()) break;
                const int ind = static_cast<int>(look.size()) - static_cast<int>(trimLeft(look).size());
                const bool isItem = lt[0] == '-' && (lt.size() == 1 || lt[1] == ' ' || lt[1] == '\t');
                if (isItem) {
                    const std::string item = trim(lt.substr(1));
                    if (!item.empty()) list.push(parseScalar(item));
                    sawList = true;
                    ++j;
                    continue;
                }
                if (ind >= 2) {
                    const size_t kv = findSeparator(lt, sep);
                    if (kv != std::string::npos) {
                        nested.set(unquoteKey(lt.substr(0, kv)), parseScalar(lt.substr(kv + 1)));
                        sawNested = true;
                        ++j;
                        continue;
                    }
                }
                break;
            }
            if (sawList) {
                current->set(key, list);
            } else if (sawNested) {
                current->set(key, nested);
            } else {
                current->set(key, Value(""));
            }
            i = j - 1;
            continue;
        }

        current->set(key, parseScalar(rawValue));
    }

    return root;
}

FrontMatter splitFrontMatter(const std::string& raw) {
    FrontMatter fm;
    std::string text = raw;
    // Strip a UTF-8 BOM and leading blank lines.
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB && static_cast<unsigned char>(text[2]) == 0xBF) {
        text.erase(0, 3);
    }
    std::string trimmed = trimLeft(text);
    if (!startsWith(trimmed, "---")) {
        fm.body = text;
        return fm;
    }
    const size_t firstNl = trimmed.find('\n');
    if (firstNl == std::string::npos) {
        fm.body = text;
        return fm;
    }
    const std::string firstLine = trim(trimmed.substr(0, firstNl));
    if (firstLine != "---") {
        fm.body = text;
        return fm;
    }
    const std::string rest = trimmed.substr(firstNl + 1);
    const std::vector<std::string> lines = splitLines(rest);
    size_t endLine = std::string::npos;
    for (size_t i = 0; i < lines.size(); ++i) {
        const std::string t = trim(lines[i]);
        if (t == "---" || t == "...") {
            endLine = i;
            break;
        }
    }
    if (endLine == std::string::npos) {
        fm.body = text;
        return fm;
    }
    std::string block;
    for (size_t i = 0; i < endLine; ++i) {
        block += lines[i];
        block += '\n';
    }
    std::string body;
    for (size_t i = endLine + 1; i < lines.size(); ++i) {
        body += lines[i];
        if (i + 1 < lines.size()) body += '\n';
    }
    fm.present = true;
    fm.data = parseDataBlock(block, ':', fm.errors);
    fm.body = body;
    return fm;
}

std::string Config::absolute(const std::string& path) const {
    std::string base = baseUrl.empty() ? std::string() : trimRight(baseUrl);
    while (!base.empty() && base.back() == '/') base.pop_back();
    if (path.empty()) return base + "/";
    if (!path.empty() && path.front() == '/') return base + path;
    return base + "/" + path;
}

bool hasConfigFile(const std::string& utf8Root) {
    return !findConfigFile(toPath(utf8Root)).empty();
}

bool loadConfig(const std::string& utf8Root, Config& cfg, std::string& error) {
    const fs::path root = toPath(utf8Root);
    const fs::path found = findConfigFile(root);
    if (found.empty()) {
        error = "no statigen.toml found in " + toUtf8(root);
        return false;
    }
    const std::string text = readFile(found);
    if (text.empty()) {
        error = "config file is empty: " + toUtf8(found);
        return false;
    }
    std::vector<std::string> issues;
    Value data = parseDataBlock(text, '=', issues);
    // Allow an optional [site] table in addition to top-level keys.
    if (Value* siteTable = data.get("site")) {
        if (siteTable->isObject()) {
            const Value copy = *siteTable;
            for (const auto& kv : copy.entries()) {
                if (!data.has(kv.first)) data.set(kv.first, kv.second);
            }
        }
    }
    for (const auto& issue : issues) cfg.warnings.push_back(toUtf8(found.filename()) + ": " + issue);

    const Value* build = data.get("build");

    auto str = [&](const char* key, std::string& out) {
        if (data.has(key)) out = data.getString(key, out);
    };
    auto num = [&](const char* key, int& out) {
        if (data.has(key)) out = static_cast<int>(data.getInt(key, out));
    };
    auto flag = [&](const char* key, bool& out) {
        if (data.has(key)) out = data.getBool(key, out);
    };
    auto buildStr = [&](const char* key, std::string& out) {
        if (build && build->has(key)) out = build->getString(key, out);
    };
    auto buildFlag = [&](const char* key, bool& out) {
        if (build && build->has(key)) out = build->getBool(key, out);
    };
    auto buildNum = [&](const char* key, int& out) {
        if (build && build->has(key)) out = static_cast<int>(build->getInt(key, out));
    };

    str("title", cfg.title);
    str("description", cfg.description);
    str("base_url", cfg.baseUrl);
    str("author", cfg.author);
    str("copyright", cfg.copyright);
    str("language", cfg.language);
    str("date_format", cfg.dateFormat);
    str("style", cfg.style);
    str("pattern", cfg.pattern);
    str("paper_margin", cfg.paperMargin);
    str("posts_section", cfg.postsSection);
    str("list_template", cfg.listTemplate);
    str("feed_path", cfg.feedPath);
    str("sitemap_path", cfg.sitemapPath);

    flag("minify", cfg.minify);
    flag("highlight", cfg.highlight);
    flag("smart_typography", cfg.smartTypo);
    flag("emoji", cfg.emoji);
    flag("footnotes", cfg.footnotes);
    flag("tables", cfg.tables);
    flag("sitemap", cfg.sitemap);
    flag("feed", cfg.feed);
    flag("robots", cfg.robots);
    flag("tag_pages", cfg.tagPages);
    flag("pretty_urls", cfg.prettyUrls);
    num("feed_count", cfg.feedCount);
    num("paginate", cfg.paginate);
    num("words_per_minute", cfg.wordsPerMinute);
    num("paper_grid", cfg.paperGrid);

    buildStr("content_dir", cfg.contentDir);
    buildStr("output_dir", cfg.outputDir);
    buildStr("templates_dir", cfg.templatesDir);
    buildStr("static_dir", cfg.staticDir);
    buildStr("posts_section", cfg.postsSection);
    buildStr("list_template", cfg.listTemplate);
    buildStr("feed_path", cfg.feedPath);
    buildStr("sitemap_path", cfg.sitemapPath);
    buildStr("style", cfg.style);
    buildStr("pattern", cfg.pattern);
    buildStr("paper_margin", cfg.paperMargin);
    buildFlag("minify", cfg.minify);
    buildFlag("highlight", cfg.highlight);
    buildFlag("smart_typography", cfg.smartTypo);
    buildFlag("emoji", cfg.emoji);
    buildFlag("footnotes", cfg.footnotes);
    buildFlag("tables", cfg.tables);
    buildFlag("sitemap", cfg.sitemap);
    buildFlag("feed", cfg.feed);
    buildFlag("robots", cfg.robots);
    buildFlag("tag_pages", cfg.tagPages);
    buildFlag("pretty_urls", cfg.prettyUrls);
    buildFlag("clean_output", cfg.cleanOutput);
    buildFlag("palettes_js", cfg.palettesJs);
    buildNum("feed_count", cfg.feedCount);
    buildNum("paginate", cfg.paginate);
    buildNum("words_per_minute", cfg.wordsPerMinute);
    buildNum("paper_grid", cfg.paperGrid);

    cfg.data = data;
    return true;
}

bool loadCopyrightSetting(const std::string& utf8Root, std::string& value, bool& present,
                          std::string& error) {
    value.clear();
    present = false;
    const fs::path root = toPath(utf8Root);
    const fs::path found = findConfigFile(root);
    if (found.empty()) {
        error = "no statigen.toml found in " + toUtf8(root);
        return false;
    }
    const std::string text = readFile(found);
    if (text.empty()) {
        error = "config file is empty: " + toUtf8(found);
        return false;
    }
    std::vector<std::string> issues;
    const Value data = parseDataBlock(text, '=', issues);
    if (data.has("copyright")) {
        present = true;
        value = data.getString("copyright");
        return true;
    }
    const Value* site = data.get("site");
    if (site && site->isObject() && site->has("copyright")) {
        present = true;
        value = site->getString("copyright");
    }
    return true;
}

bool saveCopyrightSetting(const std::string& utf8Root, const std::string& value, std::string& error) {
    const fs::path root = toPath(utf8Root);
    const fs::path found = findConfigFile(root);
    if (found.empty()) {
        error = "no statigen.toml found in " + toUtf8(root);
        return false;
    }
    const std::string text = readFile(found);
    if (text.empty()) {
        error = "config file is empty: " + toUtf8(found);
        return false;
    }

    const std::string newline = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    std::vector<std::string> lines = splitLines(text);

    int top = -1, site = -1, firstTable = -1;
    std::string section;
    for (size_t i = 0; i < lines.size(); ++i) {
        const std::string cleaned = stripComment(lines[i]);
        const std::string t = trim(cleaned);
        if (t.empty()) continue;
        if (t.front() == '[' && t.back() == ']') {
            if (firstTable < 0) firstTable = static_cast<int>(i);
            section = trim(t.substr(1, t.size() - 2));
            continue;
        }
        const size_t pos = findSeparator(cleaned, '=');
        if (pos == std::string::npos || unquoteKey(cleaned.substr(0, pos)) != "copyright") continue;
        if (section.empty()) {
            if (top < 0) top = static_cast<int>(i);
        } else if (section == "site") {
            if (site < 0) site = static_cast<int>(i);
        }
    }

    const int target = top >= 0 ? top : site;
    if (value.empty()) {
        if (target < 0) return true;
        lines.erase(lines.begin() + target);
    } else {
        const std::string line = "copyright = " + tomlString(value);
        if (target >= 0) {
            lines[target] = line;
        } else {
            const int at = firstTable >= 0 ? firstTable : static_cast<int>(lines.size());
            lines.insert(lines.begin() + at, line);
        }
    }

    std::string out = join(lines, newline);
    if (!out.empty() && text.back() == '\n') out += newline;
    if (!writeFile(found, out)) {
        error = "could not write " + toUtf8(found);
        return false;
    }
    return true;
}

}  // namespace sg
