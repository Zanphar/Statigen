#include "themes.hpp"

#include <cctype>
#include <cstdlib>

#include "common.hpp"

namespace sg {
namespace {

const char* kSans =
    "ui-sans-serif, system-ui, -apple-system, \"Segoe UI\", Roboto, Helvetica, Arial, sans-serif";
const char* kSerif = "ui-serif, Georgia, Cambria, \"Times New Roman\", Times, serif";

// --bg, --fg, --muted, --accent, --line, --surface for the light appearance.
// `type` carries the values that do not change with the colour scheme.
struct StyleSpec {
    const char* id;
    const char* label;
    const char* light;
    const char* dark;
    const char* type;
};

const StyleSpec kStyles[] = {
    {"default", "Default",
     "--bg:#ffffff;--fg:#16181d;--muted:#5d6472;--accent:#2563eb;--line:#e6e8ec;--surface:#f6f7f9;",
     "--bg:#0f1115;--fg:#e8eaf0;--muted:#9aa2b1;--accent:#7aa2ff;--line:#232733;--surface:#171a21;",
     "--radius:10px;--max-width:44rem;--font-body:ui-sans-serif;--font-heading:inherit;"},

    {"corporate", "Corporate",
     "--bg:#f6f8fb;--fg:#0d1b2a;--muted:#5a6b80;--accent:#1557c0;--line:#dde5ee;--surface:#ffffff;",
     "--bg:#0b1220;--fg:#e6ecf5;--muted:#93a3b8;--accent:#6ea8ff;--line:#1e293b;--surface:#131c2b;",
     "--radius:8px;--max-width:52rem;--font-body:ui-sans-serif;--font-heading:inherit;"},

    {"business", "Business",
     "--bg:#faf9f6;--fg:#1b1b1b;--muted:#5f6368;--accent:#0f766e;--line:#e5e2da;--surface:#ffffff;",
     "--bg:#12130f;--fg:#ecebe4;--muted:#a3a396;--accent:#42bcab;--line:#26271f;--surface:#191b15;",
     "--radius:6px;--max-width:48rem;--font-body:ui-sans-serif;--font-heading:inherit;"},

    {"enterprise", "Enterprise",
     "--bg:#ffffff;--fg:#0b0f14;--muted:#4b5563;--accent:#0f4c81;--line:#dfe5ec;--surface:#f4f7fa;",
     "--bg:#0a0e13;--fg:#e5e9ef;--muted:#8f9aa8;--accent:#5aa2e0;--line:#1c242e;--surface:#121821;",
     "--radius:4px;--max-width:56rem;--font-body:ui-sans-serif;--font-heading:inherit;"},

    {"professional", "Professional",
     "--bg:#fdfdfc;--fg:#141414;--muted:#57534e;--accent:#1f6feb;--line:#e7e5e4;--surface:#f5f4f2;",
     "--bg:#0e0e0d;--fg:#eceae7;--muted:#a8a29e;--accent:#7aa8ff;--line:#262523;--surface:#161614;",
     "--radius:6px;--max-width:46rem;--font-body:ui-sans-serif;--font-heading:ui-serif;"},

    {"personal", "Personal",
     "--bg:#fdf9f3;--fg:#2b2118;--muted:#7a6a58;--accent:#c2410c;--line:#ece2d3;--surface:#fffdf8;",
     "--bg:#171310;--fg:#efe6da;--muted:#a89886;--accent:#f08a4b;--line:#2b241e;--surface:#1f1a16;",
     "--radius:12px;--max-width:40rem;--font-body:ui-serif;--font-heading:ui-serif;"},

    {"hobby", "Hobby",
     "--bg:#fffdfa;--fg:#221a14;--muted:#7c6a5b;--accent:#db2777;--line:#f2e7dd;--surface:#fff7f0;",
     "--bg:#17120f;--fg:#f3e9e1;--muted:#b09c8c;--accent:#f472b6;--line:#2a211b;--surface:#1f1713;",
     "--radius:16px;--max-width:42rem;--font-body:ui-sans-serif;--font-heading:inherit;"},

    {"intimate", "Intimate",
     "--bg:#fbf6f7;--fg:#241a1f;--muted:#7a6470;--accent:#a3547a;--line:#ecdde2;--surface:#fffafb;",
     "--bg:#161013;--fg:#f0e4e8;--muted:#b09aa4;--accent:#d98cab;--line:#2a2026;--surface:#1e171a;",
     "--radius:14px;--max-width:38rem;--font-body:ui-serif;--font-heading:ui-serif;"},

    {"romance", "Romance",
     "--bg:#fff7f8;--fg:#22151a;--muted:#796069;--accent:#e11d48;--line:#f4dfe4;--surface:#fffbfc;",
     "--bg:#170d10;--fg:#f5e6ea;--muted:#b79aa3;--accent:#fb7185;--line:#2b1b21;--surface:#1f1418;",
     "--radius:18px;--max-width:40rem;--font-body:ui-serif;--font-heading:ui-serif;"},

    {"love", "Love",
     "--bg:#fffafa;--fg:#200f14;--muted:#7a5c66;--accent:#be123c;--line:#f2dde1;--surface:#fff5f6;",
     "--bg:#150a0d;--fg:#f7e8ec;--muted:#b99ba4;--accent:#f43f5e;--line:#2a171d;--surface:#1e1014;",
     "--radius:20px;--max-width:38rem;--font-body:ui-serif;--font-heading:ui-serif;"},

    {"spiritual", "Spiritual",
     "--bg:#f7f8f3;--fg:#20241d;--muted:#6b7263;--accent:#5f8068;--line:#e3e7dc;--surface:#fdfef9;",
     "--bg:#10120e;--fg:#e9ece3;--muted:#a3ab97;--accent:#9bbf9f;--line:#232a20;--surface:#181c15;",
     "--radius:12px;--max-width:40rem;--font-body:ui-serif;--font-heading:ui-serif;"},

    {"religious", "Religious",
     "--bg:#fbf8f1;--fg:#1f1a13;--muted:#6f6350;--accent:#8a3d1a;--line:#e8e0cf;--surface:#fffdf7;",
     "--bg:#130f0a;--fg:#f0e8d8;--muted:#b3a894;--accent:#c98a52;--line:#2a2318;--surface:#1c1710;",
     "--radius:4px;--max-width:44rem;--font-body:ui-sans-serif;--font-heading:ui-serif;"},
};

struct PatternSpec {
    const char* id;
    const char* label;
    const char* rule;  // empty for "none"
};

const PatternSpec kPatterns[] = {
    {"none", "None", ""},
    {"grid", "Grid",
     "background-image:linear-gradient(to right,var(--line) 1px,transparent 1px),"
     "linear-gradient(to bottom,var(--line) 1px,transparent 1px);background-size:32px 32px;"},
    // Paper is assembled by paperRule(): the margin colour is configurable.
    {"paper", "Paper", ""},
    // Composition is assembled by compositionRule(): ruled lines and a fixed
    // red notebook margin.
    {"composition", "Composition", ""},
    {"dots", "Dots",
     "background-image:radial-gradient(var(--line) 1.4px,transparent 1.4px);"
     "background-size:20px 20px;"},
    {"diagonal", "Diagonal",
     "background-image:repeating-linear-gradient(-45deg,transparent 0 10px,var(--surface) 10px 20px);"},
    {"crosshatch", "Crosshatch",
     "background-image:repeating-linear-gradient(45deg,var(--line) 0 1px,transparent 1px 18px),"
     "repeating-linear-gradient(-45deg,var(--line) 0 1px,transparent 1px 18px);"},
    {"waves", "Waves",
     "background-image:radial-gradient(circle at 50% 100%,transparent 13px,var(--surface) 14px);"
     "background-size:40px 20px;"},
};

const StyleSpec* findStyle(const std::string& id) {
    for (const auto& style : kStyles) {
        if (id == style.id) return &style;
    }
    return nullptr;
}

const PatternSpec* findPattern(const std::string& id) {
    for (const auto& pattern : kPatterns) {
        if (id == pattern.id) return &pattern;
    }
    return nullptr;
}

std::size_t findCaseInsensitive(const std::string& haystack, const std::string& needle,
                                std::size_t from = 0) {
    if (needle.empty() || haystack.size() < needle.size()) return std::string::npos;
    for (std::size_t i = from; i + needle.size() <= haystack.size(); ++i) {
        bool match = true;
        for (std::size_t j = 0; j < needle.size(); ++j) {
            const unsigned char a = static_cast<unsigned char>(haystack[i + j]);
            const unsigned char b = static_cast<unsigned char>(needle[j]);
            if (std::tolower(a) != std::tolower(b)) {
                match = false;
                break;
            }
        }
        if (match) return i;
    }
    return std::string::npos;
}

std::string fontStack(const char* css) {
    // The type block stores a sentinel that maps to the full stack.
    if (std::string(css) == "ui-serif") return kSerif;
    if (std::string(css) == "inherit") return "inherit";
    return kSans;
}

std::string typeDeclarations(const StyleSpec& style) {
    // --radius and --max-width are copied verbatim; the two font entries are
    // replaced with real font stacks.
    std::string out;
    const std::string type = style.type;
    std::size_t start = 0;
    while (start < type.size()) {
        std::size_t end = type.find(';', start);
        if (end == std::string::npos) end = type.size();
        const std::string decl = type.substr(start, end - start);
        const std::size_t colon = decl.find(':');
        if (colon != std::string::npos) {
            const std::string name = decl.substr(0, colon);
            const std::string value = decl.substr(colon + 1);
            if (name == "--font-body" || name == "--font-heading") {
                out += name + ":" + fontStack(value.c_str()) + ";";
            } else {
                out += decl + ";";
            }
        }
        start = end + 1;
    }
    return out;
}

}  // namespace

const ThemePreset kPaperMargins[] = {
    {"accent", "Accent colour"},
    {"red", "Classic red"},
};

const std::vector<ThemePreset>& themeStyles() {
    static const std::vector<ThemePreset> list = [] {
        std::vector<ThemePreset> out;
        for (const auto& style : kStyles) out.push_back({style.id, style.label});
        return out;
    }();
    return list;
}

const std::vector<ThemePreset>& themePatterns() {
    static const std::vector<ThemePreset> list = [] {
        std::vector<ThemePreset> out;
        for (const auto& pattern : kPatterns) out.push_back({pattern.id, pattern.label});
        return out;
    }();
    return list;
}

ThemeSwatch themeSwatch(const std::string& styleId) {
    auto color = [](const std::string& spec, const char* name) {
        const std::string key = std::string("--") + name + ":#";
        const size_t at = spec.find(key);
        if (at == std::string::npos || at + key.size() + 6 > spec.size()) return 0u;
        return static_cast<unsigned int>(
            std::strtoul(spec.substr(at + key.size(), 6).c_str(), nullptr, 16));
    };

    const StyleSpec* style = findStyle(styleId);
    if (!style) style = findStyle("default");
    const std::string light = style ? style->light : std::string();
    const std::string dark = style ? style->dark : std::string();
    auto read = [&](const std::string& spec) {
        ThemePalette palette;
        palette.bg = color(spec, "bg");
        palette.fg = color(spec, "fg");
        palette.muted = color(spec, "muted");
        palette.accent = color(spec, "accent");
        palette.line = color(spec, "line");
        palette.surface = color(spec, "surface");
        return palette;
    };
    ThemeSwatch swatch;
    swatch.light = read(light);
    swatch.dark = read(dark);
    return swatch;
}

const std::vector<ThemePreset>& themePaperMargins() {
    static const std::vector<ThemePreset> list = [] {
        std::vector<ThemePreset> out;
        for (const auto& margin : kPaperMargins) out.push_back({margin.id, margin.label});
        return out;
    }();
    return list;
}

bool isKnownStyle(const std::string& id) { return findStyle(id) != nullptr; }
bool isKnownPattern(const std::string& id) { return findPattern(id) != nullptr; }

bool isKnownPaperMargin(const std::string& id) {
    for (const auto& preset : kPaperMargins) {
        if (id == preset.id) return true;
    }
    return false;
}

std::string styleLabel(const std::string& id) {
    const StyleSpec* style = findStyle(id);
    return style ? style->label : id;
}

std::string patternLabel(const std::string& id) {
    const PatternSpec* pattern = findPattern(id);
    return pattern ? pattern->label : id;
}

std::string paperMarginLabel(const std::string& id) {
    for (const auto& preset : kPaperMargins) {
        if (id == preset.id) return preset.label;
    }
    return id;
}

namespace {

// Squared graph paper: a grid of `grid` pixels, a 2px rule on every fifth
// line and a margin rule at the left of the text column, drawn in the style's
// accent unless the classic red was asked for. Layers are listed top first, so
// the margin and the heavy rules stay visible over the fine grid. color-mix
// keeps the fine grid faint; browsers without it use --line and --muted.
std::string paperRule(const std::string& marginId, int grid) {
    const bool classic = marginId == "red";
    const std::string fallback = classic ? "rgba(198,74,74,0.5)" : "var(--accent)";
    const std::string modern = classic ? "rgba(198,74,74,0.72)"
                                       : "color-mix(in srgb,var(--accent) 65%,transparent)";
    auto px = [](int value) { return std::to_string(value) + "px"; };
    const std::string fineStart = px(grid - 1);
    const std::string fineEnd = px(grid);
    const std::string heavyStart = px(grid * 5 - 2);
    const std::string heavyEnd = px(grid * 5);

    std::string css =
        "--paper-margin:calc(50% - var(--max-width) / 2 + 2px);"
        "background-image:"
        "linear-gradient(to right,transparent 0 var(--paper-margin)," +
        fallback +
        " var(--paper-margin) calc(var(--paper-margin) + 1px),"
        "transparent calc(var(--paper-margin) + 1px)),"
        "repeating-linear-gradient(to right,transparent 0 " + heavyStart +
        ",var(--muted) " + heavyStart + " " + heavyEnd +
        "),"
        "repeating-linear-gradient(to bottom,transparent 0 " + heavyStart +
        ",var(--muted) " + heavyStart + " " + heavyEnd +
        "),"
        "repeating-linear-gradient(to right,transparent 0 " + fineStart +
        ",var(--line) " + fineStart + " " + fineEnd + "),"
        "repeating-linear-gradient(to bottom,transparent 0 " + fineStart +
        ",var(--line) " + fineStart + " " + fineEnd + ");";
    css +=
        "background-image:"
        "linear-gradient(to right,transparent 0 var(--paper-margin)," +
        modern +
        " var(--paper-margin) calc(var(--paper-margin) + 1px),"
        "transparent calc(var(--paper-margin) + 1px)),"
        "repeating-linear-gradient(to right,transparent 0 " + heavyStart +
        ",color-mix(in srgb,var(--fg) 45%,transparent) " + heavyStart + " " + heavyEnd +
        "),"
        "repeating-linear-gradient(to bottom,transparent 0 " + heavyStart +
        ",color-mix(in srgb,var(--fg) 45%,transparent) " + heavyStart + " " + heavyEnd +
        "),"
        "repeating-linear-gradient(to right,transparent 0 " + fineStart +
        ",color-mix(in srgb,var(--line) 50%,transparent) " + fineStart + " " + fineEnd +
        "),"
        "repeating-linear-gradient(to bottom,transparent 0 " + fineStart +
        ",color-mix(in srgb,var(--line) 50%,transparent) " + fineStart + " " + fineEnd +
        ");";
    return css;
}

// College-ruled composition paper: evenly spaced horizontal rules in the
// style's accent and the classic red margin down the left of the text column.
// The first background-image is the fallback for browsers without color-mix().
std::string compositionRule() {
    const std::string margin = "rgba(198,74,74,0.72)";
    std::string css =
        "--composition-margin:max(14px,calc(50% - var(--max-width) / 2 - 20px));"
        "background-image:"
        "linear-gradient(to right,transparent 0 var(--composition-margin)," +
        margin +
        " var(--composition-margin) calc(var(--composition-margin) + 1px),"
        "transparent calc(var(--composition-margin) + 1px)),"
        "repeating-linear-gradient(to bottom,transparent 0 27px,var(--line) 27px 28px);";
    css +=
        "background-image:"
        "linear-gradient(to right,transparent 0 var(--composition-margin)," +
        margin +
        " var(--composition-margin) calc(var(--composition-margin) + 1px),"
        "transparent calc(var(--composition-margin) + 1px)),"
        "repeating-linear-gradient(to bottom,transparent 0 27px,"
        "color-mix(in srgb,var(--accent) 42%,transparent) 27px 28px);";
    return css;
}

}  // namespace

std::string themeCss(const std::string& styleId, const std::string& patternId,
                     const std::string& marginId, int grid) {
    const StyleSpec* style = findStyle(styleId);
    if (!style) style = findStyle("default");
    const PatternSpec* activePattern = findPattern(patternId);

    std::string css = "/* Statigen theme: " + std::string(style->label) + " / " +
                      (activePattern ? activePattern->label : "None") + " */\n";
    css += ":root{" + std::string(style->light) + typeDeclarations(*style) + "}\n";
    css += "@media (prefers-color-scheme: dark){:root{" + std::string(style->dark) + "}}\n";
    css += "body{background-color:var(--bg);color:var(--fg);font-family:var(--font-body);}\n";
    css += "h1,h2,h3,h4,h5,h6{font-family:var(--font-heading);}\n";
    css += "a{color:var(--accent);}\n";
    css += ".container,.site-header{max-width:var(--max-width);}\n";
    css += ".site-header{border-bottom-color:var(--line);}\n";
    css += "pre,.toc,.tag-list a{border-radius:var(--radius);}\n";
    // Every backdrop is written, not only the selected one, so a page can
    // switch data-pattern at runtime (the website's pattern cards do).
    for (const auto& pattern : kPatterns) {
        const std::string id = pattern.id;
        if (id == "none") continue;
        const std::string rule =
            id == "paper"
                ? paperRule(isKnownPaperMargin(marginId) ? marginId : "accent", grid)
                : (id == "composition" ? compositionRule() : std::string(pattern.rule));
        if (!rule.empty()) {
            css += "html[data-pattern=\"" + id + "\"] body{" + rule + "}\n";
        }
    }
    return css;
}

namespace {

std::string trim(std::string value) {
    const size_t first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return std::string();
    const size_t last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

std::vector<std::pair<std::string, std::string>> declarations(const std::string& block) {
    std::vector<std::pair<std::string, std::string>> out;
    size_t start = 0;
    while (start < block.size()) {
        const size_t end = block.find(';', start);
        const std::string decl = block.substr(start, end == std::string::npos ? end : end - start);
        const size_t colon = decl.find(':');
        if (colon != std::string::npos) {
            const std::string key = trim(decl.substr(0, colon));
            const std::string value = trim(decl.substr(colon + 1));
            if (!key.empty()) out.emplace_back(key, value);
        }
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return out;
}

std::string jsonEscape(const std::string& value) {
    std::string out;
    for (const char c : value) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out;
}

}  // namespace

std::string palettesJs() {
    std::string out =
        "// Generated by Statigen from the style table in src/themes.cpp.\n"
        "// Do not edit: Statigen regenerates this file when it is referenced.\n"
        "window.STATIGEN_PALETTES = {\n";

    const auto& styles = themeStyles();
    for (size_t index = 0; index < styles.size(); ++index) {
        const std::string css = themeCss(styles[index].id, "none");
        const size_t rootAt = css.find(":root{");
        const size_t rootEnd = rootAt == std::string::npos ? std::string::npos : css.find('}', rootAt);
        std::vector<std::pair<std::string, std::string>> light;
        if (rootAt != std::string::npos && rootEnd != std::string::npos) {
            light = declarations(css.substr(rootAt + 6, rootEnd - rootAt - 6));
        }

        // Dark mode only overrides the colours; the typography values from the
        // light block still apply, so keep them in the generated dark map too.
        std::vector<std::pair<std::string, std::string>> dark = light;
        const std::string darkStart = "@media (prefers-color-scheme: dark){:root{";
        const size_t darkAt = css.find(darkStart);
        if (darkAt != std::string::npos) {
            const size_t bodyStart = darkAt + darkStart.size();
            const size_t bodyEnd = css.find('}', bodyStart);
            for (const auto& declaration : declarations(css.substr(bodyStart, bodyEnd - bodyStart))) {
                bool replaced = false;
                for (auto& existing : dark) {
                    if (existing.first == declaration.first) {
                        existing.second = declaration.second;
                        replaced = true;
                        break;
                    }
                }
                if (!replaced) dark.push_back(declaration);
            }
        }

        auto emit = [&](const std::vector<std::pair<std::string, std::string>>& values) {
            std::string result = "{";
            for (size_t i = 0; i < values.size(); ++i) {
                if (i > 0) result += ", ";
                result += "\"" + values[i].first + "\": \"" + jsonEscape(values[i].second) + "\"";
            }
            return result + "}";
        };

        out += "  \"" + styles[index].id + "\": {\n    light: " + emit(light) +
               ",\n    dark: " + emit(dark) + "\n  }";
        out += index + 1 == styles.size() ? "\n" : ",\n";
    }
    out += "};\n";
    return out;
}

std::string decorateDocument(std::string html, const std::string& styleId,
                             const std::string& patternId) {
    if (html.empty()) return html;

    const std::string attributes = " data-style=\"" + styleId + "\" data-pattern=\"" + patternId +
                                   "\"";
    const std::size_t htmlTag = findCaseInsensitive(html, "<html");
    if (htmlTag != std::string::npos) {
        const std::size_t close = html.find('>', htmlTag);
        if (close != std::string::npos) html.insert(close, attributes);
    }

    const std::size_t head = findCaseInsensitive(html, "</head>");
    if (head != std::string::npos) {
        html.insert(head, "  <link rel=\"stylesheet\" href=\"/theme.css\">\n");
    }
    return html;
}

}  // namespace sg
