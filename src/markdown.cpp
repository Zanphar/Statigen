#include "markdown.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <map>
#include <set>
#include <string>

#include "common.hpp"
#include "highlight.hpp"

namespace sg {
namespace {

bool isSpaceCh(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
bool isBlank(std::string_view s) {
    for (char c : s)
        if (!isSpaceCh(c)) return false;
    return true;
}

int indentOf(std::string_view s) {
    int cols = 0;
    for (char c : s) {
        if (c == ' ') ++cols;
        else if (c == '\t') cols += 4;
        else break;
    }
    return cols;
}

std::string stripIndent(std::string_view s, int cols) {
    size_t i = 0;
    int taken = 0;
    while (i < s.size() && taken < cols) {
        if (s[i] == ' ') {
            ++taken;
            ++i;
        } else if (s[i] == '\t') {
            taken += 4;
            ++i;
        } else {
            break;
        }
    }
    return std::string(s.substr(i));
}

bool onlyChars(std::string_view s, char c) {
    bool any = false;
    for (char ch : s) {
        if (ch == ' ' || ch == '\t') continue;
        if (ch != c) return false;
        any = true;
    }
    return any;
}

bool isHrLine(std::string_view t) {
    for (char c : {'-', '*', '_'}) {
        if (!t.empty() && t[0] == c && onlyChars(t, c)) {
            int count = 0;
            for (char ch : t)
                if (ch == c) ++count;
            if (count >= 3) return true;
        }
    }
    return false;
}

bool fenceOpen(std::string_view t, char& ch, int& len, std::string& info) {
    if (t.size() < 3) return false;
    const char c = t[0];
    if (c != '`' && c != '~') return false;
    size_t n = 0;
    while (n < t.size() && t[n] == c) ++n;
    if (n < 3) return false;
    ch = c;
    len = static_cast<int>(n);
    info = trim(t.substr(n));
    if (c == '`' && info.find('`') != std::string::npos) return false;
    return true;
}

bool fenceClose(std::string_view t, char ch, int len) {
    size_t n = 0;
    while (n < t.size() && t[n] == ch) ++n;
    if (static_cast<int>(n) < len) return false;
    for (size_t i = n; i < t.size(); ++i)
        if (!isSpaceCh(t[i])) return false;
    return true;
}

bool atxHeading(std::string_view t, int& level, std::string& text) {
    size_t n = 0;
    while (n < t.size() && t[n] == '#') ++n;
    if (n < 1 || n > 6) return false;
    if (n < t.size() && t[n] != ' ') return false;
    level = static_cast<int>(n);
    std::string body = trim(t.substr(n));
    // optional closing sequence
    size_t e = body.size();
    while (e > 0 && body[e - 1] == '#') --e;
    if (e < body.size() && (e == 0 || body[e - 1] == ' ')) body = trimRight(body.substr(0, e));
    text = body;
    return true;
}

bool setextUnderline(std::string_view t, int& level) {
    if (t.empty()) return false;
    if (onlyChars(t, '=')) {
        level = 1;
        return true;
    }
    if (onlyChars(t, '-') && t.size() >= 1) {
        level = 2;
        return true;
    }
    return false;
}

struct Marker {
    bool ordered = false;
    int indent = 0;
    size_t contentPos = 0;
    int contentIndent = 0;
    int start = 1;
    char bullet = 0;
};

bool parseMarker(const std::string& line, Marker& m) {
    size_t i = 0;
    int indent = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) {
        indent += line[i] == '\t' ? 4 : 1;
        ++i;
    }
    if (indent > 3) return false;
    if (i >= line.size()) return false;
    const size_t markerStart = i;
    bool ordered = false;
    int start = 1;
    char bullet = 0;
    if (line[i] == '-' || line[i] == '+' || line[i] == '*') {
        bullet = line[i];
        ++i;
    } else if (std::isdigit(static_cast<unsigned char>(line[i]))) {
        size_t j = i;
        while (j < line.size() && std::isdigit(static_cast<unsigned char>(line[j]))) ++j;
        if (j - i > 9) return false;
        if (j >= line.size() || (line[j] != '.' && line[j] != ')')) return false;
        start = std::atoi(line.substr(i, j - i).c_str());
        i = j + 1;
        ordered = true;
    } else {
        return false;
    }
    const size_t afterMarker = i;
    if (i < line.size() && line[i] != ' ' && line[i] != '\t') return false;
    int spaces = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) {
        spaces += line[i] == '\t' ? 4 : 1;
        ++i;
    }
    const int markerLen = static_cast<int>(afterMarker - markerStart);
    int contentIndent;
    size_t contentPos;
    if (i >= line.size()) {
        contentIndent = indent + markerLen + 1;
        contentPos = line.size();
    } else if (spaces > 4) {
        contentIndent = indent + markerLen + 1;
        contentPos = afterMarker + 1;
    } else {
        contentIndent = indent + markerLen + spaces;
        contentPos = i;
    }
    m.ordered = ordered;
    m.indent = indent;
    m.contentPos = contentPos;
    m.contentIndent = contentIndent;
    m.start = start;
    m.bullet = bullet;
    return true;
}

bool isKnownBlockTag(std::string_view name) {
    static const char* tags[] = {
        "address", "article", "aside",  "blockquote", "details", "dialog",  "div",    "dl",
        "fieldset", "figcaption", "figure", "footer", "form",  "h1",      "h2",     "h3",
        "h4",      "h5",       "h6",    "header",  "hgroup",  "hr",      "iframe", "main",
        "nav",     "ol",       "p",     "pre",     "script",  "section", "style",  "table",
        "ul",      "video",    "canvas", "svg",    "math",    "template", "audio", "dl",
    };
    for (const char* t : tags)
        if (name == t) return true;
    return false;
}

bool htmlBlockStart(std::string_view t) {
    if (t.size() < 2 || t[0] != '<') return false;
    if (startsWith(t, "<!--") || startsWith(t, "<!") || startsWith(t, "<?")) return true;
    size_t i = 1;
    if (t[i] == '/') ++i;
    size_t start = i;
    while (i < t.size() && (std::isalnum(static_cast<unsigned char>(t[i])) || t[i] == '-')) ++i;
    if (i == start) return false;
    const std::string name = toLower(t.substr(start, i - start));
    if (!isKnownBlockTag(name)) return false;
    // `<http://...>` is an autolink, not a block.
    if (t.find(' ') == std::string_view::npos && t.back() == '>' && t.find(':') != std::string_view::npos &&
        t.find(':') < t.find('>'))
        return false;
    return true;
}

std::string normalizeRefId(std::string_view id) {
    std::string out;
    bool space = false;
    for (char c : trim(id)) {
        if (isSpaceCh(c)) {
            space = true;
            continue;
        }
        if (space && !out.empty()) out += ' ';
        space = false;
        out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

struct EmoticonSpec {
    const char* text;
    const char* emoji;
    bool word = false;          // require non-word characters on both sides
    bool noDigitAfter = false;  // avoid times such as 12:30
    char forbiddenNext = 0;
};

// Longest forms come first where two entries share a prefix.
const EmoticonSpec kEmoticons[] = {
    // Laughing and happy faces.
    {":'-D", "😂"},
    {":'D", "😂"},
    {":-D", "😄"},
    {":D", "😄"},
    {";-P", "😜"},
    {";P", "😜"},
    {":-P", "😛"},
    {":P", "😛"},
    {":-p", "😛"},
    {":p", "😛"},
    {":-b", "😛"},
    {":b", "😛"},
    {":-*", "😘"},
    {":*", "😘"},
    {":-3", "😺"},
    {":3", "😺", false, true},
    {"XD", "😆", true},
    {"xD", "😆", true},
    {"8-)", "😎", true},
    {"8)", "😎", true},
    {"B-)", "😎", true},
    {"B)", "😎", true},
    {"O:)", "😇", true},
    {"0:)", "😇", true},
    {"^_^", "😊", true},
    {"^^", "😊", true},
    {":-)", "🙂"},
    {":)", "🙂"},
    {";-)", "😉"},
    {";)", "😉"},
    {":-]", "😏"},
    {":]", "😏"},
    {":-}", "😏"},
    {":}", "😏"},
    // Winking, teasing and sadness.
    {":'-(", "😢"},
    {":'(", "😢"},
    {";-(", "😢"},
    {";(", "😢"},
    {":-(", "🙁"},
    {":(", "🙁"},
    {":-c", "🙁"},
    {":c", "🙁"},
    {"T_T", "😭", true},
    {"T.T", "😭", true},
    // Surprise, confusion and annoyance.
    {":-O", "😮"},
    {":O", "😮"},
    {":-o", "😮"},
    {":o", "😮"},
    {":-0", "😮"},
    {":-/", "😕", true, false, '/'},
    {":/", "😕", true, false, '/'},
    {":-\\", "😕", true},
    {":\\", "😕", true},
    {":-|", "😐"},
    {":|", "😐"},
    {"-_-", "😐"},
    {"-.-", "😑"},
    {">:-(", "😠", true},
    {">:(", "😠", true},
    {":-@", "😡"},
    {":@", "😡"},
    {">_<", "😣", true},
    {"<_<", "😒", true},
    {">_>", "😒", true},
    // Tired, smug and miscellaneous faces.
    {":-Z", "😴"},
    {":Z", "😴"},
    {":-9", "😋", false, true},
    {":9", "😋", false, true},
    {":-!", "😱"},
    {":!", "😱"},
    {":?", "😕"},
    {":-$", "😳"},
    {":$", "😳"},
    {":-x", "😶"},
    {":x", "😶"},
    {":-X", "😶"},
    {":X", "😶"},
    {":-&", "😖"},
    {":&", "😖"},
    {"O_O", "😳", true},
    {"o_O", "😳", true},
    {"O_o", "😳", true},
    // Hearts.
    {"</3", "💔", true},
    {"<3", "❤️", true},
};

struct ShortcodeSpec {
    const char* name;
    const char* emoji;
};

// Common GitHub/Slack-style names. Aliases are intentional.
const ShortcodeSpec kShortcodes[] = {
    {"+1", "👍"}, {"-1", "👎"}, {"thumbsup", "👍"}, {"thumbsdown", "👎"}, {"100", "💯"},
    {"smile", "😄"}, {"smiley", "😃"}, {"grin", "😁"}, {"grinning", "😀"},
    {"joy", "😂"}, {"laughing", "😆"}, {"satisfied", "😆"}, {"wink", "😉"},
    {"blush", "😊"}, {"relaxed", "☺️"}, {"yum", "😋"}, {"heart_eyes", "😍"},
    {"rofl", "🤣"}, {"lol", "😆"},
    {"stuck_out_tongue", "😛"}, {"stuck_out_tongue_winking_eye", "😜"},
    {"stuck_out_tongue_closed_eyes", "😝"}, {"zany_face", "🤪"},
    {"thinking", "🤔"}, {"neutral_face", "😐"}, {"expressionless", "😑"},
    {"no_mouth", "😶"}, {"smirk", "😏"}, {"unamused", "😒"}, {"roll_eyes", "🙄"},
    {"grimacing", "😬"}, {"lying_face", "🤥"}, {"relieved", "😌"},
    {"pensive", "😔"}, {"sleepy", "😪"}, {"sleeping", "😴"}, {"mask", "😷"},
    {"face_with_thermometer", "🤒"}, {"face_with_head_bandage", "🤕"},
    {"nauseated_face", "🤢"}, {"sneezing_face", "🤧"}, {"hot_face", "🥵"},
    {"cold_face", "🥶"}, {"woozy_face", "🥴"}, {"dizzy_face", "😵"},
    {"exploding_head", "🤯"}, {"cowboy_hat_face", "🤠"}, {"partying_face", "🥳"},
    {"sunglasses", "😎"}, {"nerd_face", "🤓"}, {"monocle_face", "🧐"},
    {"confused", "😕"}, {"worried", "😟"}, {"slightly_frowning_face", "🙁"},
    {"frowning_face", "☹️"}, {"open_mouth", "😮"}, {"hushed", "😯"},
    {"astonished", "😲"}, {"flushed", "😳"}, {"pleading_face", "🥺"},
    {"fearful", "😨"}, {"cold_sweat", "😰"}, {"disappointed_relieved", "😥"},
    {"cry", "😢"}, {"sob", "😭"}, {"scream", "😱"}, {"confounded", "😖"},
    {"persevere", "😣"}, {"disappointed", "😞"}, {"sweat", "😓"},
    {"weary", "😩"}, {"tired_face", "😫"}, {"yawning_face", "🥱"},
    {"triumph", "😤"}, {"angry", "😠"}, {"rage", "😡"}, {"pout", "😡"},
    {"smiling_imp", "😈"}, {"imp", "👿"}, {"skull", "💀"}, {"ghost", "👻"},
    {"alien", "👽"}, {"robot", "🤖"}, {"poop", "💩"}, {"hankey", "💩"},
    {"see_no_evil", "🙈"}, {"hear_no_evil", "🙉"}, {"speak_no_evil", "🙊"},
    {"heart", "❤️"}, {"broken_heart", "💔"}, {"heartpulse", "💗"},
    {"two_hearts", "💕"}, {"sparkling_heart", "💖"}, {"cupid", "💘"},
    {"gift_heart", "💝"}, {"revolving_hearts", "💞"},
    {"fire", "🔥"}, {"rocket", "🚀"}, {"sparkles", "✨"}, {"star", "⭐"},
    {"star2", "🌟"}, {"dizzy", "💫"}, {"zap", "⚡"}, {"boom", "💥"},
    {"collision", "💥"}, {"tada", "🎉"}, {"confetti_ball", "🎊"}, {"gift", "🎁"},
    {"balloon", "🎈"}, {"warning", "⚠️"}, {"white_check_mark", "✅"},
    {"heavy_check_mark", "✔️"}, {"x", "❌"}, {"negative_squared_cross_mark", "❎"},
    {"question", "❓"}, {"exclamation", "❗"}, {"eyes", "👀"}, {"wave", "👋"},
    {"clap", "👏"}, {"pray", "🙏"}, {"muscle", "💪"}, {"ok_hand", "👌"},
    {"v", "✌️"}, {"crossed_fingers", "🤞"}, {"metal", "🤘"},
    {"point_right", "👉"}, {"point_left", "👈"}, {"point_up", "☝️"},
    {"point_down", "👇"}, {"raised_hands", "🙌"}, {"shrug", "🤷"},
    {"facepalm", "🤦"}, {"coffee", "☕"}, {"beer", "🍺"}, {"beers", "🍻"},
    {"wine_glass", "🍷"}, {"pizza", "🍕"}, {"hamburger", "🍔"}, {"cake", "🍰"},
    {"apple", "🍎"}, {"sunny", "☀️"}, {"cloud", "☁️"}, {"rainbow", "🌈"},
    {"umbrella", "☔"}, {"snowflake", "❄️"}, {"snowman", "⛄"}, {"ocean", "🌊"},
    {"earth_americas", "🌎"}, {"cat", "🐱"}, {"dog", "🐶"}, {"penguin", "🐧"},
    {"unicorn", "🦄"}, {"dragon", "🐉"}, {"bug", "🐛"}, {"bee", "🐝"},
    {"butterfly", "🦋"}, {"rose", "🌹"}, {"sunflower", "🌻"},
    {"four_leaf_clover", "🍀"}, {"maple_leaf", "🍁"}, {"christmas_tree", "🎄"},
    {"jack_o_lantern", "🎃"},
};

bool isEmojiWord(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}

bool emojiAt(const std::string& s, size_t pos, std::string_view& emoji, size_t& length) {
    for (const auto& spec : kEmoticons) {
        const size_t len = std::strlen(spec.text);
        if (s.compare(pos, len, spec.text) != 0) continue;
        if (spec.word) {
            if (pos > 0 && isEmojiWord(s[pos - 1])) continue;
            if (pos + len < s.size() && isEmojiWord(s[pos + len])) continue;
        }
        if (spec.noDigitAfter && pos + len < s.size() &&
            std::isdigit(static_cast<unsigned char>(s[pos + len])))
            continue;
        if (spec.forbiddenNext && pos + len < s.size() && s[pos + len] == spec.forbiddenNext)
            continue;
        emoji = spec.emoji;
        length = len;
        return true;
    }
    return false;
}

bool shortcodeAt(const std::string& s, size_t pos, std::string_view& emoji, size_t& length) {
    if (pos >= s.size() || s[pos] != ':') return false;
    size_t end = pos + 1;
    while (end < s.size() &&
           (std::isalnum(static_cast<unsigned char>(s[end])) || s[end] == '_' ||
            s[end] == '+' || s[end] == '-'))
        ++end;
    if (end == pos + 1 || end >= s.size() || s[end] != ':') return false;
    const std::string name = s.substr(pos + 1, end - pos - 1);
    for (const auto& spec : kShortcodes) {
        if (name != spec.name) continue;
        emoji = spec.emoji;
        length = end - pos + 1;
        return true;
    }
    return false;
}

struct RefDef {
    std::string url;
    std::string title;
};

std::vector<std::string> splitTableRow(std::string_view line) {
    std::vector<std::string> cells;
    std::string cur;
    bool escaped = false;
    for (size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (escaped) {
            if (c != '|') cur += '\\';
            cur += c;
            escaped = false;
            continue;
        }
        if (c == '\\') {
            escaped = true;
            continue;
        }
        if (c == '|') {
            cells.push_back(cur);
            cur.clear();
            continue;
        }
        cur += c;
    }
    if (escaped) cur += '\\';
    cells.push_back(cur);
    // Drop the empty cells produced by leading/trailing pipes.
    std::string t = trim(line);
    if (!cells.empty() && !t.empty() && t.front() == '|') cells.erase(cells.begin());
    if (!cells.empty() && !t.empty() && t.back() == '|') cells.pop_back();
    for (auto& c : cells) c = trim(c);
    return cells;
}

bool tableDelimiter(std::string_view line, std::vector<int>& aligns) {
    if (line.find('|') == std::string_view::npos) return false;
    const auto cells = splitTableRow(line);
    if (cells.empty()) return false;
    aligns.clear();
    for (const auto& cell : cells) {
        std::string x = trim(cell);
        if (x.empty()) return false;
        int a = 0;
        if (x.front() == ':') {
            a = 1;
            x.erase(x.begin());
        }
        if (!x.empty() && x.back() == ':') {
            a = (a == 1) ? 2 : 3;
            x.pop_back();
        }
        if (x.empty() || x.find_first_not_of('-') != std::string::npos) return false;
        aligns.push_back(a);
    }
    return !aligns.empty();
}

class Parser {
public:
    Parser(std::string source, const MdOptions& opt) : src_(std::move(source)), opt_(opt) {
        lines_ = splitLines(src_);
        prescan();
    }

    MdResult run() {
        MdResult result;
        result.html = renderBlocks(lines_, false);
        if (!footOrder_.empty()) {
            result.html += "<section class=\"footnotes\">\n<hr>\n<ol>\n";
            for (size_t i = 0; i < footOrder_.size(); ++i) {
                const std::string& id = footOrder_[i];
                const std::string number = std::to_string(footNumber(id));
                result.html += "<li id=\"fn-" + number + "\">";
                result.html += inlineText(footDefs_[id]);
                result.html += " <a class=\"fn-back\" href=\"#fnref-" + number + "\" aria-label=\"Back to reference\">&#8617;</a>";
                result.html += "</li>\n";
            }
            result.html += "</ol>\n</section>\n";
        }
        result.headings = headings_;
        result.toc = buildToc();
        result.plain = decodeEntities(stripTags(result.html));
        result.words = static_cast<int>(splitWhitespace(result.plain).size());
        return result;
    }

private:
    // ------------------------------------------------------------- pre-scanning
    void prescan() {
        for (size_t i = 0; i < lines_.size(); ++i) {
            const std::string t = trim(lines_[i]);
            if (t.empty() || indentOf(lines_[i]) > 3) continue;
            if (t[0] != '[') continue;

            if (t.size() > 3 && t[1] == '^') {
                const size_t colon = t.find("]:");
                if (colon != std::string::npos && colon > 2) {
                    const std::string id = toLower(trim(t.substr(2, colon - 2)));
                    std::string body = trim(t.substr(colon + 2));
                    size_t j = i + 1;
                    while (j < lines_.size() && !isBlank(lines_[j]) && indentOf(lines_[j]) >= 2) {
                        body += "\n" + trim(lines_[j]);
                        ++j;
                    }
                    if (!id.empty()) footDefs_[id] = body;
                    for (size_t k = i; k < j && k < lines_.size(); ++k) lines_[k].clear();
                    if (j > 0) i = j - 1;
                    continue;
                }
            }

            const size_t close = t.find("]:");
            if (close == std::string::npos || close < 2) continue;
            const std::string id = normalizeRefId(t.substr(1, close - 1));
            std::string rest = trim(t.substr(close + 2));
            if (rest.empty()) continue;
            RefDef def;
            std::string title;
            if (rest.size() >= 2 && rest.front() == '<') {
                const size_t gt = rest.find('>');
                if (gt != std::string::npos) {
                    def.url = rest.substr(1, gt - 1);
                    rest = trim(rest.substr(gt + 1));
                }
            } else {
                const size_t sp = rest.find_first_of(" \t");
                def.url = (sp == std::string::npos) ? rest : rest.substr(0, sp);
                rest = (sp == std::string::npos) ? std::string() : trim(rest.substr(sp));
            }
            if (rest.size() >= 2 && (rest.front() == '"' || rest.front() == '\'') && rest.back() == rest.front()) {
                title = rest.substr(1, rest.size() - 2);
            } else if (rest.size() >= 2 && rest.front() == '(' && rest.back() == ')') {
                title = rest.substr(1, rest.size() - 2);
            }
            if (def.url.size() >= 2 && def.url.front() == '<' && def.url.back() == '>')
                def.url = def.url.substr(1, def.url.size() - 2);
            def.title = title;
            if (!id.empty()) refs_[id] = def;
            lines_[i].clear();
        }
    }

    // ------------------------------------------------------------------ blocks
    std::string renderBlocks(const std::vector<std::string>& L, bool tight) {
        std::string out;
        size_t i = 0;
        const size_t n = L.size();
        while (i < n) {
            const std::string& line = L[i];
            if (isBlank(line)) {
                ++i;
                continue;
            }
            const int indent = indentOf(line);
            const std::string t = trim(line);

            // fenced code
            {
                char fenceChar = 0;
                int fenceLen = 0;
                std::string info;
                if (indent <= 3 && fenceOpen(t, fenceChar, fenceLen, info)) {
                    std::vector<std::string> body;
                    size_t j = i + 1;
                    while (j < n) {
                        const std::string tj = trim(L[j]);
                        if (indentOf(L[j]) <= 3 && fenceClose(tj, fenceChar, fenceLen)) {
                            ++j;
                            break;
                        }
                        body.push_back(stripIndent(L[j], indent));
                        ++j;
                    }
                    std::string code;
                    for (const auto& b : body) {
                        code += b;
                        code += '\n';
                    }
                    std::string lang = info;
                    const size_t sp = lang.find_first_of(" \t{");
                    if (sp != std::string::npos) lang = lang.substr(0, sp);
                    out += "<pre><code";
                    if (!lang.empty()) out += " class=\"language-" + htmlEscape(lang) + "\"";
                    out += ">";
                    out += opt_.highlight ? highlightCode(code, lang) : htmlEscape(code);
                    out += "</code></pre>\n";
                    i = j;
                    continue;
                }
            }

            // ATX heading
            {
                int level = 0;
                std::string text;
                if (indent <= 3 && atxHeading(t, level, text)) {
                    addHeading(level, text, out);
                    ++i;
                    continue;
                }
            }

            // horizontal rule
            if (indent <= 3 && isHrLine(t)) {
                out += "<hr>\n";
                ++i;
                continue;
            }

            // blockquote
            if (indent <= 3 && !t.empty() && t[0] == '>') {
                std::vector<std::string> inner;
                while (i < n) {
                    const std::string ln = L[i];
                    const std::string tl = trimLeft(ln);
                    if (!tl.empty() && tl[0] == '>') {
                        std::string rest = tl.substr(1);
                        if (!rest.empty() && rest[0] == ' ') rest.erase(rest.begin());
                        inner.push_back(rest);
                        ++i;
                        continue;
                    }
                    if (isBlank(ln)) break;
                    // lazy continuation
                    bool cut = false;
                    Marker mk;
                    if (parseMarker(tl, mk) || isHrLine(trim(tl)) || htmlBlockStart(trim(tl)) || tl[0] == '#' ||
                        tl[0] == '>') {
                        cut = true;
                    }
                    if (cut) break;
                    inner.push_back(tl);
                    ++i;
                }
                out += "<blockquote>\n";
                out += renderBlocks(inner, false);
                out += "</blockquote>\n";
                continue;
            }

            // list
            {
                Marker mk;
                if (parseMarker(line, mk)) {
                    out += renderList(L, i);
                    continue;
                }
            }

            // HTML block
            if (indent <= 3 && htmlBlockStart(t)) {
                while (i < n && !isBlank(L[i])) {
                    out += L[i];
                    out += '\n';
                    ++i;
                }
                continue;
            }

            // indented code block
            if (indent >= 4) {
                std::vector<std::string> body;
                while (i < n && (isBlank(L[i]) || indentOf(L[i]) >= 4)) {
                    body.push_back(stripIndent(L[i], 4));
                    ++i;
                }
                while (!body.empty() && isBlank(body.back())) body.pop_back();
                std::string code;
                for (const auto& b : body) {
                    code += b;
                    code += '\n';
                }
                out += "<pre><code>";
                out += opt_.highlight ? highlightCode(code, "") : htmlEscape(code);
                out += "</code></pre>\n";
                continue;
            }

            // table
            if (opt_.tables && i + 1 < n && t.find('|') != std::string::npos) {
                std::vector<int> aligns;
                if (tableDelimiter(trim(L[i + 1]), aligns)) {
                    const auto header = splitTableRow(t);
                    if (!header.empty()) {
                        out += "<div class=\"table-wrap\"><table>\n<thead>\n<tr>";
                        for (size_t c = 0; c < header.size(); ++c) {
                            out += "<th" + alignAttr(aligns, c) + ">" + inlineText(header[c]) + "</th>";
                        }
                        out += "</tr>\n</thead>\n<tbody>\n";
                        size_t j = i + 2;
                        while (j < n && !isBlank(L[j]) && L[j].find('|') != std::string::npos &&
                               !isHrLine(trim(L[j]))) {
                            const auto cells = splitTableRow(trim(L[j]));
                            out += "<tr>";
                            for (size_t c = 0; c < header.size(); ++c) {
                                const std::string cell = (c < cells.size()) ? cells[c] : std::string();
                                out += "<td" + alignAttr(aligns, c) + ">" + inlineText(cell) + "</td>";
                            }
                            out += "</tr>\n";
                            ++j;
                        }
                        out += "</tbody>\n</table></div>\n";
                        i = j;
                        continue;
                    }
                }
            }

            // setext heading
            if (i + 1 < n) {
                int level = 0;
                if (indentOf(L[i + 1]) <= 3 && setextUnderline(trim(L[i + 1]), level)) {
                    addHeading(level, t, out);
                    i += 2;
                    continue;
                }
            }

            // paragraph
            {
                std::vector<std::string> para;
                while (i < n && !isBlank(L[i])) {
                    if (!para.empty() && interruptsParagraph(L[i])) break;
                    para.push_back(trimLeft(L[i]));
                    ++i;
                }
                std::string joined;
                for (size_t k = 0; k < para.size(); ++k) {
                    if (k) joined += '\n';
                    joined += para[k];
                }
                if (tight) {
                    out += inlineText(joined);
                } else {
                    out += "<p>" + inlineText(joined) + "</p>\n";
                }
            }
        }
        return out;
    }

    static std::string alignAttr(const std::vector<int>& aligns, size_t col) {
        if (col >= aligns.size()) return {};
        switch (aligns[col]) {
            case 1: return " style=\"text-align:left\"";
            case 2: return " style=\"text-align:center\"";
            case 3: return " style=\"text-align:right\"";
            default: return {};
        }
    }

    bool interruptsParagraph(const std::string& line) const {
        const std::string t = trim(line);
        if (t.empty()) return true;
        if (indentOf(line) > 3) return false;
        char fc = 0;
        int fl = 0;
        std::string info;
        if (fenceOpen(t, fc, fl, info)) return true;
        int level = 0;
        std::string text;
        if (atxHeading(t, level, text)) return true;
        if (isHrLine(t)) return true;
        if (t[0] == '>') return true;
        if (htmlBlockStart(t)) return true;
        Marker mk;
        if (parseMarker(line, mk)) return true;
        return false;
    }

    std::string renderList(const std::vector<std::string>& L, size_t& i) {
        const size_t n = L.size();
        Marker first;
        if (!parseMarker(L[i], first)) return {};
        const int baseIndent = first.indent;
        const bool ordered = first.ordered;
        const int startNumber = first.start;

        std::vector<std::vector<std::string>> items;
        bool loose = false;

        size_t idx = i;
        while (idx < n) {
            Marker mk;
            if (!parseMarker(L[idx], mk)) break;
            if (mk.indent != baseIndent || mk.ordered != ordered) break;

            std::vector<std::string> item;
            item.push_back(L[idx].size() > mk.contentPos ? L[idx].substr(mk.contentPos) : std::string());
            const int contentIndent = mk.contentIndent;
            ++idx;

            while (idx < n) {
                const std::string& ln = L[idx];
                if (isBlank(ln)) {
                    size_t k = idx + 1;
                    while (k < n && isBlank(L[k])) ++k;
                    if (k >= n) {
                        idx = n;
                        break;
                    }
                    Marker nm;
                    const bool nextItem = parseMarker(L[k], nm) && nm.indent == baseIndent;
                    const int nextIndent = indentOf(L[k]);
                    if (nextItem || nextIndent >= contentIndent) {
                        item.push_back("");
                        loose = true;
                        ++idx;
                        continue;
                    }
                    idx = k;
                    break;
                }
                Marker nm;
                if (parseMarker(ln, nm) && nm.indent == baseIndent) break;
                const int ind = indentOf(ln);
                if (ind >= contentIndent) {
                    item.push_back(stripIndent(ln, contentIndent));
                    ++idx;
                    continue;
                }
                if (!item.empty() && isBlank(item.back())) {
                    // A dedented line after a blank ends the list.
                    break;
                }
                if (ind > baseIndent) {
                    item.push_back(stripIndent(ln, ind));
                    ++idx;
                    continue;
                }
                if (interruptsParagraph(ln)) break;
                // lazy continuation of a paragraph
                item.push_back(trimLeft(ln));
                ++idx;
            }
            items.push_back(item);
        }

        std::string out;
        const bool anyTask = opt_.taskLists && listHasTask(items);
        if (ordered) {
            out += "<ol";
            if (startNumber != 1) out += " start=\"" + std::to_string(startNumber) + "\"";
            out += ">\n";
        } else {
            out += "<ul";
            if (anyTask) out += " class=\"task-list\"";
            out += ">\n";
        }

        for (auto item : items) {
            std::string prefixHtml;
            if (opt_.taskLists && !item.empty()) {
                const std::string& firstLine = item.front();
                if (firstLine.size() >= 3 && firstLine[0] == '[' && firstLine[2] == ']' &&
                    (firstLine[1] == ' ' || firstLine[1] == 'x' || firstLine[1] == 'X')) {
                    const bool checked = firstLine[1] == 'x' || firstLine[1] == 'X';
                    const std::string rest = trimLeft(firstLine.substr(3));
                    item.front() = rest;
                    prefixHtml = checked ? "<input type=\"checkbox\" checked disabled> "
                                         : "<input type=\"checkbox\" disabled> ";
                }
            }
            out += "<li>";
            out += prefixHtml;
            std::string inner = renderBlocks(item, !loose);
            inner = trimRight(inner);
            out += inner;
            out += "</li>\n";
        }
        out += ordered ? "</ol>\n" : "</ul>\n";
        i = idx;
        return out;
    }

    static bool listHasTask(const std::vector<std::vector<std::string>>& items) {
        for (const auto& item : items) {
            if (item.empty()) continue;
            const std::string& l = item.front();
            if (l.size() >= 3 && l[0] == '[' && l[2] == ']' &&
                (l[1] == ' ' || l[1] == 'x' || l[1] == 'X'))
                return true;
        }
        return false;
    }

    // ----------------------------------------------------------------- headings
    void addHeading(int level, const std::string& text, std::string& html) {
        std::string id = slugify(stripTags(inlineText(text)));
        if (id.empty()) id = "section";
        if (usedIds_.count(id)) {
            int k = 2;
            std::string candidate = id + "-" + std::to_string(k);
            while (usedIds_.count(candidate)) {
                ++k;
                candidate = id + "-" + std::to_string(k);
            }
            id = candidate;
        }
        usedIds_.insert(id);
        const std::string inner = inlineText(text);
        const std::string tag = "h" + std::to_string(level);
        html += "<" + tag;
        if (opt_.anchors) html += " id=\"" + htmlEscape(id) + "\"";
        html += ">" + inner + "</" + tag + ">\n";
        headings_.push_back({level, id, text, inner});
    }

    std::string buildToc() const {
        std::string out;
        for (const auto& h : headings_) {
            if (h.level < 2 || h.level > 4) continue;
            if (out.empty()) out = "<nav class=\"toc\" aria-label=\"Table of contents\">\n<ol>\n";
            out += "<li class=\"toc-l" + std::to_string(h.level) + "\"><a href=\"#" + htmlEscape(h.id) + "\">" +
                   h.html + "</a></li>\n";
        }
        if (!out.empty()) out += "</ol>\n</nav>\n";
        return out;
    }

    // ------------------------------------------------------------------- inline
    int footNumber(const std::string& id) {
        auto it = footNumbers_.find(id);
        if (it != footNumbers_.end()) return it->second;
        footOrder_.push_back(id);
        const int num = static_cast<int>(footOrder_.size());
        footNumbers_[id] = num;
        return num;
    }

    static std::string escapeChar(char c) {
        switch (c) {
            case '&': return "&amp;";
            case '<': return "&lt;";
            case '>': return "&gt;";
            case '"': return "&quot;";
            default: return std::string(1, c);
        }
    }

    static size_t matchBracket(const std::string& s, size_t open) {
        int depth = 0;
        size_t i = open;
        while (i < s.size()) {
            const char c = s[i];
            if (c == '\\' && i + 1 < s.size()) {
                i += 2;
                continue;
            }
            if (c == '`') {
                size_t run = 0;
                while (i + run < s.size() && s[i + run] == '`') ++run;
                const size_t close = s.find(std::string(run, '`'), i + run);
                if (close != std::string::npos) {
                    i = close + run;
                    continue;
                }
                i += run;
                continue;
            }
            if (c == '[') ++depth;
            else if (c == ']') {
                --depth;
                if (depth == 0) return i;
            }
            ++i;
        }
        return std::string::npos;
    }

    static bool parseDestination(const std::string& s, size_t paren, std::string& url, std::string& title,
                                 size_t& end) {
        size_t i = paren + 1;
        auto skipWs = [&] {
            while (i < s.size() && isSpaceCh(s[i])) ++i;
        };
        skipWs();
        if (i >= s.size()) return false;
        if (s[i] == '<') {
            const size_t close = s.find('>', i + 1);
            if (close == std::string::npos) return false;
            url = s.substr(i + 1, close - i - 1);
            i = close + 1;
        } else {
            const size_t start = i;
            int depth = 0;
            while (i < s.size()) {
                const char c = s[i];
                if (c == '\\' && i + 1 < s.size()) {
                    i += 2;
                    continue;
                }
                if (c == '(') {
                    ++depth;
                } else if (c == ')') {
                    if (depth == 0) break;
                    --depth;
                } else if (isSpaceCh(c)) {
                    break;
                }
                ++i;
            }
            url = s.substr(start, i - start);
        }
        skipWs();
        if (i < s.size() && (s[i] == '"' || s[i] == '\'')) {
            const char q = s[i];
            const size_t close = s.find(q, i + 1);
            if (close == std::string::npos) return false;
            title = s.substr(i + 1, close - i - 1);
            i = close + 1;
            skipWs();
        } else if (i < s.size() && s[i] == '(') {
            const size_t close = s.find(')', i + 1);
            if (close == std::string::npos) return false;
            title = s.substr(i + 1, close - i - 1);
            i = close + 1;
            skipWs();
        }
        if (i >= s.size() || s[i] != ')') return false;
        end = i + 1;
        return true;
    }

    std::string inlineText(const std::string& s) {
        std::string out;
        out.reserve(s.size() + 16);
        size_t i = 0;
        const size_t n = s.size();

        auto linkHtml = [&](const std::string& label, const std::string& url, const std::string& title) {
            std::string h = "<a href=\"" + htmlEscape(url) + "\"";
            if (!title.empty()) h += " title=\"" + htmlEscape(title) + "\"";
            h += ">" + inlineText(label) + "</a>";
            return h;
        };

        while (i < n) {
            const char c = s[i];

            if (c == '\\' && i + 1 < n) {
                const char d = s[i + 1];
                if (d == '\n') {
                    out += "<br>\n";
                    i += 2;
                    continue;
                }
                if (std::strchr("\\`*_{}[]()#+-.!|~>\"'&$<:;", d)) {
                    out += escapeChar(d);
                    i += 2;
                    continue;
                }
                out += '\\';
                ++i;
                continue;
            }

            if (opt_.emoji) {
                std::string_view emoji;
                size_t length = 0;
                if (c == ':' && shortcodeAt(s, i, emoji, length)) {
                    out.append(emoji);
                    i += length;
                    continue;
                }
                if (emojiAt(s, i, emoji, length)) {
                    out.append(emoji);
                    i += length;
                    continue;
                }
            }

            if (c == '`') {
                size_t run = 0;
                while (i + run < n && s[i + run] == '`') ++run;
                const size_t close = s.find(std::string(run, '`'), i + run);
                if (close != std::string::npos) {
                    std::string code = s.substr(i + run, close - i - run);
                    if (code.size() >= 2 && code.front() == ' ' && code.back() == ' ' &&
                        code.find_first_not_of(' ') != std::string::npos) {
                        code = code.substr(1, code.size() - 2);
                    }
                    out += "<code>" + htmlEscape(code) + "</code>";
                    i = close + run;
                    continue;
                }
                out += std::string(run, '`');
                i += run;
                continue;
            }

            if (c == '!' && i + 1 < n && s[i + 1] == '[') {
                const size_t close = matchBracket(s, i + 1);
                if (close != std::string::npos) {
                    const std::string alt = s.substr(i + 2, close - i - 2);
                    const size_t after = close + 1;
                    std::string url, title;
                    size_t end = 0;
                    bool ok = false;
                    if (after < n && s[after] == '(' && parseDestination(s, after, url, title, end)) {
                        ok = true;
                    } else if (after < n && s[after] == '[') {
                        const size_t rc = s.find(']', after + 1);
                        if (rc != std::string::npos) {
                            std::string id = trim(s.substr(after + 1, rc - after - 1));
                            if (id.empty()) id = alt;
                            auto it = refs_.find(normalizeRefId(id));
                            if (it != refs_.end()) {
                                url = it->second.url;
                                title = it->second.title;
                                end = rc + 1;
                                ok = true;
                            }
                        }
                    } else {
                        auto it = refs_.find(normalizeRefId(alt));
                        if (it != refs_.end()) {
                            url = it->second.url;
                            title = it->second.title;
                            end = close + 1;
                            ok = true;
                        }
                    }
                    if (ok) {
                        out += "<img src=\"" + htmlEscape(url) + "\" alt=\"" +
                               htmlEscape(decodeEntities(stripTags(inlineText(alt)))) + "\"";
                        if (!title.empty()) out += " title=\"" + htmlEscape(title) + "\"";
                        out += " loading=\"lazy\" decoding=\"async\">";
                        i = end;
                        continue;
                    }
                }
                out += '!';
                ++i;
                continue;
            }

            if (c == '[') {
                const size_t close = matchBracket(s, i);
                if (close != std::string::npos) {
                    const std::string label = s.substr(i + 1, close - i - 1);
                    if (!label.empty() && label[0] == '^' && opt_.footnotes) {
                        const std::string id = toLower(trim(label.substr(1)));
                        if (footDefs_.count(id)) {
                            const int num = footNumber(id);
                            const std::string sn = std::to_string(num);
                            out += "<sup class=\"fn-ref\" id=\"fnref-" + sn + "\"><a href=\"#fn-" + sn + "\">" +
                                   sn + "</a></sup>";
                            i = close + 1;
                            continue;
                        }
                    }
                    const size_t after = close + 1;
                    bool done = false;
                    if (after < n && s[after] == '(') {
                        std::string url, title;
                        size_t end = 0;
                        if (parseDestination(s, after, url, title, end)) {
                            out += linkHtml(label, url, title);
                            i = end;
                            done = true;
                        }
                    }
                    if (!done && after < n && s[after] == '[') {
                        const size_t rc = s.find(']', after + 1);
                        if (rc != std::string::npos) {
                            std::string id = trim(s.substr(after + 1, rc - after - 1));
                            if (id.empty()) id = label;
                            auto it = refs_.find(normalizeRefId(id));
                            if (it != refs_.end()) {
                                out += linkHtml(label, it->second.url, it->second.title);
                                i = rc + 1;
                                done = true;
                            }
                        }
                    }
                    if (!done) {
                        auto it = refs_.find(normalizeRefId(label));
                        if (it != refs_.end()) {
                            out += linkHtml(label, it->second.url, it->second.title);
                            i = close + 1;
                            done = true;
                        }
                    }
                    if (done) continue;
                }
                out += '[';
                ++i;
                continue;
            }

            if (c == '<') {
                const size_t close = s.find('>', i + 1);
                if (close != std::string::npos) {
                    const std::string inside = s.substr(i + 1, close - i - 1);
                    if (!inside.empty() &&
                        (startsWith(toLower(inside), "http://") || startsWith(toLower(inside), "https://") ||
                         startsWith(toLower(inside), "mailto:"))) {
                        std::string href = inside;
                        if (startsWith(toLower(inside), "mailto:")) href = inside;
                        out += "<a href=\"" + htmlEscape(href) + "\">" + htmlEscape(inside) + "</a>";
                        i = close + 1;
                        continue;
                    }
                    if (inside.find('@') != std::string::npos && inside.find(' ') == std::string::npos &&
                        inside.find('/') == std::string::npos) {
                        out += "<a href=\"mailto:" + htmlEscape(inside) + "\">" + htmlEscape(inside) + "</a>";
                        i = close + 1;
                        continue;
                    }
                    if ((!inside.empty() && (std::isalpha(static_cast<unsigned char>(inside[0])) ||
                                             inside[0] == '/' || inside[0] == '!')) ||
                        startsWith(inside, "!--")) {
                        // raw inline HTML
                        out += s.substr(i, close - i + 1);
                        i = close + 1;
                        continue;
                    }
                }
                out += "&lt;";
                ++i;
                continue;
            }

            if (c == '&') {
                size_t j = i + 1;
                if (j < n && s[j] == '#') ++j;
                const size_t digitsStart = j;
                while (j < n && std::isalnum(static_cast<unsigned char>(s[j]))) ++j;
                if (j > digitsStart && j < n && s[j] == ';') {
                    out += s.substr(i, j - i + 1);
                    i = j + 1;
                    continue;
                }
                out += "&amp;";
                ++i;
                continue;
            }

            if (c == '*' || c == '_' || c == '~') {
                size_t run = 0;
                while (i + run < n && s[i + run] == c) ++run;
                const bool tilde = (c == '~');
                size_t use = 0;
                if (tilde) {
                    if (run >= 2) use = 2;
                } else if (run >= 3) {
                    use = 3;
                } else if (run == 2) {
                    use = 2;
                } else {
                    use = 1;
                }
                const char prev = (i > 0) ? s[i - 1] : '\0';
                const char next = (i + use < n) ? s[i + use] : '\0';
                bool canOpen = next != '\0' && !isSpaceCh(next);
                if (c == '_' && prev != '\0' && std::isalnum(static_cast<unsigned char>(prev))) canOpen = false;
                if (use == 0) canOpen = false;

                bool matched = false;
                if (canOpen) {
                    const std::string delim(use, c);
                    size_t search = i + use;
                    while (search + use <= n) {
                        const size_t k = s.find(delim, search);
                        if (k == std::string::npos) break;
                        const char before = (k > 0) ? s[k - 1] : '\0';
                        const char after = (k + use < n) ? s[k + use] : '\0';
                        bool canClose = before != '\0' && !isSpaceCh(before);
                        if (c == '_' && after != '\0' && std::isalnum(static_cast<unsigned char>(after))) canClose = false;
                        if (tilde && use == 2 && s.compare(k, 2, "~~") != 0) canClose = false;
                        if (canClose && k > i + use) {
                            const std::string inner = s.substr(i + use, k - i - use);
                            const std::string body = inlineText(inner);
                            if (use == 3) {
                                out += "<em><strong>" + body + "</strong></em>";
                            } else if (use == 2) {
                                out += tilde ? ("<del>" + body + "</del>") : ("<strong>" + body + "</strong>");
                            } else {
                                out += "<em>" + body + "</em>";
                            }
                            i = k + use;
                            matched = true;
                            break;
                        }
                        search = k + 1;
                    }
                }
                if (matched) continue;
                out += std::string(use > 0 ? use : 1, c);
                i += (use > 0 ? use : 1);
                continue;
            }

            if (c == '\n') {
                bool hard = false;
                if (out.size() >= 2 && out[out.size() - 1] == ' ' && out[out.size() - 2] == ' ') hard = true;
                while (!out.empty() && out.back() == ' ') out.pop_back();
                if (opt_.hardWrap) hard = true;
                out += hard ? "<br>\n" : "\n";
                ++i;
                continue;
            }

            if (c == '"' && opt_.smart) {
                const char prev = (i > 0) ? s[i - 1] : '\0';
                const bool opening = prev == '\0' || isSpaceCh(prev) || std::strchr("([{<-–—", prev);
                out += opening ? "&ldquo;" : "&rdquo;";
                ++i;
                continue;
            }

            if (c == '\'' && opt_.smart) {
                const char prev = (i > 0) ? s[i - 1] : '\0';
                const char next = (i + 1 < n) ? s[i + 1] : '\0';
                if (std::isalnum(static_cast<unsigned char>(prev)) && std::isalnum(static_cast<unsigned char>(next))) {
                    out += "&rsquo;";
                } else {
                    const bool opening = prev == '\0' || isSpaceCh(prev) || std::strchr("([{<-–—", prev);
                    out += opening ? "&lsquo;" : "&rsquo;";
                }
                ++i;
                continue;
            }

            if (c == '.' && opt_.smart && i + 2 < n && s[i + 1] == '.' && s[i + 2] == '.') {
                out += "&hellip;";
                i += 3;
                continue;
            }

            if (c == '-' && opt_.smart) {
                if (i + 2 < n && s[i + 1] == '-' && s[i + 2] == '-') {
                    out += "&mdash;";
                    i += 3;
                    continue;
                }
                if (i + 1 < n && s[i + 1] == '-') {
                    out += "&ndash;";
                    i += 2;
                    continue;
                }
            }

            if (opt_.autolinkBare &&
                (startsWith(std::string_view(s).substr(i), "http://") ||
                 startsWith(std::string_view(s).substr(i), "https://") ||
                 startsWith(std::string_view(s).substr(i), "www."))) {
                const char prev = (i > 0) ? s[i - 1] : '\0';
                if (prev == '\0' || isSpaceCh(prev) || std::strchr("([{\"'", prev)) {
                    size_t j = i;
                    while (j < n && !isSpaceCh(s[j]) && s[j] != '<' && s[j] != '"') ++j;
                    while (j > i && std::strchr(".,;:!?'\"*_~]", s[j - 1])) --j;
                    if (j > i && s[j - 1] == ')') {
                        int open = 0, closed = 0;
                        for (size_t k = i; k < j; ++k) {
                            if (s[k] == '(') ++open;
                            if (s[k] == ')') ++closed;
                        }
                        if (closed > open) --j;
                    }
                    if (j > i + 4) {
                        const std::string url = s.substr(i, j - i);
                        const std::string href =
                            startsWith(url, "www.") ? ("https://" + url) : url;
                        out += "<a href=\"" + htmlEscape(href) + "\">" + htmlEscape(url) + "</a>";
                        i = j;
                        continue;
                    }
                }
            }

            out += escapeChar(c);
            ++i;
        }
        return out;
    }

    std::string src_;
    MdOptions opt_;
    std::vector<std::string> lines_;
    std::map<std::string, RefDef> refs_;
    std::map<std::string, std::string> footDefs_;
    std::vector<std::string> footOrder_;
    std::map<std::string, int> footNumbers_;
    std::vector<MdHeading> headings_;
    std::set<std::string> usedIds_;
};

}  // namespace

MdResult renderMarkdown(const std::string& source, const MdOptions& options) {
    Parser p(source, options);
    return p.run();
}

}  // namespace sg
