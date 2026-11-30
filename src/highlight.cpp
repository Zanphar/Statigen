#include "highlight.hpp"

#include <algorithm>
#include <cctype>
#include <string>
#include <unordered_set>
#include <vector>

#include "common.hpp"

namespace sg {
namespace {

enum class Family { None, CLike, Python, Shell, Html, Css, Json, Sql, Yaml };

struct LangSpec {
    Family family = Family::None;
    const char* lineComment = nullptr;   // // or # style
    bool blockComment = false;           // /* ... */
    bool tripleQuote = false;            // python docstrings
    bool templateStrings = false;        // js backticks
    bool hashComment = false;
};

const std::unordered_set<std::string>& keywordsFor(Family f) {
    static const std::unordered_set<std::string> c = {
        "auto",     "break",    "case",       "const",     "continue",  "default",  "do",
        "else",     "enum",     "extern",     "for",       "goto",      "if",       "inline",
        "register", "restrict", "return",     "sizeof",    "static",    "struct",   "switch",
        "typedef",  "union",    "volatile",   "while",     "alignof",   "alignas",  "bool",
        "true",     "false",    "nullptr",    "class",     "namespace", "template", "typename",
        "public",   "private",  "protected",  "virtual",   "override",  "final",    "new",
        "delete",   "this",     "using",      "try",       "catch",     "throw",    "noexcept",
        "constexpr", "consteval", "decltype",  "static_cast", "dynamic_cast", "const_cast",
        "reinterpret_cast", "operator", "friend", "mutable", "explicit", "co_await", "co_return",
        "co_yield", "requires", "concept",    "import",    "export",    "module",   "and",
        "or",       "not",      "xor",        "asm",       "thread_local", "char8_t", "char16_t",
        "char32_t", "wchar_t",  "void",       "int",       "char",      "float",    "double",
        "long",     "short",    "signed",     "unsigned",  "size_t",    "nullptr_t",
    };
    static const std::unordered_set<std::string> js = {
        "async",    "await",    "break",   "case",      "catch",     "class",    "const",
        "continue", "debugger", "default", "delete",    "do",        "else",     "export",
        "extends",  "finally",  "for",     "from",      "function",  "get",      "if",
        "import",   "in",       "instanceof", "let",    "new",       "of",       "return",
        "set",      "static",   "super",   "switch",    "this",      "throw",    "try",
        "typeof",   "var",      "void",    "while",     "with",      "yield",    "true",
        "false",    "null",     "undefined", "interface", "type",    "enum",     "implements",
        "readonly", "as",       "satisfies", "declare", "namespace", "abstract", "public",
        "private",  "protected", "keyof",   "infer",     "never",     "unknown",  "any",
        "string",   "number",   "boolean", "object",    "symbol",    "bigint",
    };
    static const std::unordered_set<std::string> rust = {
        "as",       "async",     "await",    "break",     "const",     "continue", "crate",
        "dyn",      "else",      "enum",     "extern",    "false",     "fn",       "for",
        "if",       "impl",      "in",       "let",       "loop",      "match",    "mod",
        "move",     "mut",       "pub",      "ref",       "return",    "self",     "Self",
        "static",   "struct",    "super",    "trait",     "true",      "type",     "unsafe",
        "use",      "where",     "while",    "union",     "macro_rules", "unsafe", "box",
        "i8", "i16", "i32", "i64", "i128", "isize", "u8", "u16", "u32", "u64", "u128", "usize",
        "f32", "f64", "bool", "char", "str", "String", "Vec", "Option", "Result", "Some", "None",
        "Ok", "Err",
    };
    static const std::unordered_set<std::string> go = {
        "break",     "case",   "chan",      "const",     "continue", "default", "defer",
        "else",      "fallthrough", "for",  "func",      "go",       "goto",    "if",
        "import",    "interface", "map",    "package",   "range",    "return",  "select",
        "struct",    "switch", "type",      "var",       "true",     "false",   "nil",
        "iota",      "int",    "int8",      "int16",     "int32",    "int64",   "uint",
        "uint8",     "uint16", "uint32",    "uint64",    "float32",  "float64", "complex64",
        "complex128", "byte",  "rune",      "string",    "bool",     "error",   "make",
        "len",       "cap",    "append",    "copy",      "delete",   "panic",   "recover",
    };
    static const std::unordered_set<std::string> py = {
        "and",      "as",       "assert",   "async",     "await",    "break",    "class",
        "continue", "def",      "del",      "elif",      "else",     "except",   "False",
        "finally",  "for",      "from",     "global",    "if",       "import",   "in",
        "is",       "lambda",   "None",     "nonlocal",  "not",      "or",       "pass",
        "raise",    "return",   "True",     "try",       "while",    "with",     "yield",
        "self",     "cls",      "print",    "len",       "range",    "str",      "int",
        "float",    "dict",     "list",     "set",       "tuple",    "Exception", "ValueError",
        "TypeError", "enumerate", "zip",    "open",      "super",    "isinstance", "type",
    };
    static const std::unordered_set<std::string> sh = {
        "if",       "then",     "else",     "elif",      "fi",       "for",      "while",
        "do",       "done",     "case",     "esac",      "function", "return",   "in",
        "local",    "export",   "readonly", "unset",     "shift",    "source",   "alias",
        "echo",     "printf",   "read",     "cd",        "exit",     "set",      "trap",
        "true",     "false",    "test",     "eval",      "exec",     "sudo",
    };
    static const std::unordered_set<std::string> sql = {
        "select", "from",   "where",  "insert", "into",   "values", "update", "set",
        "delete", "create", "table",  "drop",   "alter",  "join",   "left",   "right",
        "inner",  "outer",  "on",     "group",  "by",     "order",  "having", "limit",
        "offset", "and",    "or",     "not",    "null",   "is",     "as",     "distinct",
        "count",  "sum",    "avg",    "min",    "max",    "union",  "all",    "exists",
        "primary", "key",   "foreign", "references", "index", "default", "constraint",
    };
    static const std::unordered_set<std::string> empty;

    switch (f) {
        case Family::CLike: return c;
        case Family::Python: return py;
        case Family::Shell: return sh;
        case Family::Sql: return sql;
        default: return empty;
    }
}

const std::unordered_set<std::string>& jsKeywords() {
    static const std::unordered_set<std::string> s = [] {
        std::unordered_set<std::string> v = {
            "async", "await", "break", "case", "catch", "class", "const", "continue", "debugger",
            "default", "delete", "do", "else", "export", "extends", "finally", "for", "from",
            "function", "get", "if", "import", "in", "instanceof", "let", "new", "of", "return",
            "set", "static", "super", "switch", "this", "throw", "try", "typeof", "var", "void",
            "while", "with", "yield", "true", "false", "null", "undefined", "interface", "type",
            "enum", "implements", "readonly", "as", "satisfies", "declare", "namespace", "abstract",
            "public", "private", "protected", "keyof", "infer", "never", "unknown", "any", "string",
            "number", "boolean", "object", "symbol", "bigint",
        };
        return v;
    }();
    return s;
}

const std::unordered_set<std::string>& rustKeywords() {
    static const std::unordered_set<std::string> s = [] {
        std::unordered_set<std::string> v = {
            "as", "async", "await", "break", "const", "continue", "crate", "dyn", "else", "enum",
            "extern", "false", "fn", "for", "if", "impl", "in", "let", "loop", "match", "mod",
            "move", "mut", "pub", "ref", "return", "self", "Self", "static", "struct", "super",
            "trait", "true", "type", "unsafe", "use", "where", "while", "union", "macro_rules",
            "i8", "i16", "i32", "i64", "i128", "isize", "u8", "u16", "u32", "u64", "u128", "usize",
            "f32", "f64", "bool", "char", "str",
        };
        return v;
    }();
    return s;
}

void appendSpan(std::string& out, const char* cls, std::string_view text) {
    out += "<span class=\"";
    out += cls;
    out += "\">";
    out += htmlEscape(text);
    out += "</span>";
}

void appendPlain(std::string& out, std::string_view text) {
    out += htmlEscape(text);
}

LangSpec specFor(std::string_view langIn) {
    std::string lang = toLower(trim(langIn));
    if (!lang.empty() && lang[0] == '.') lang.erase(0, 1);

    if (lang == "c" || lang == "h" || lang == "cpp" || lang == "c++" || lang == "cc" || lang == "cxx" ||
        lang == "hpp" || lang == "cs" || lang == "csharp" || lang == "java" || lang == "kotlin" ||
        lang == "kt" || lang == "swift" || lang == "php" || lang == "scala" || lang == "m" ||
        lang == "mm" || lang == "objc") {
        return LangSpec{Family::CLike, "//", true, false, false, false};
    }
    if (lang == "js" || lang == "javascript" || lang == "ts" || lang == "typescript" || lang == "jsx" ||
        lang == "tsx" || lang == "json5" || lang == "mjs" || lang == "cjs") {
        return LangSpec{Family::CLike, "//", true, false, true, false};
    }
    if (lang == "rust" || lang == "rs") return LangSpec{Family::CLike, "//", true, false, false, false};
    if (lang == "go" || lang == "golang") return LangSpec{Family::CLike, "//", true, false, true, false};
    if (lang == "python" || lang == "py" || lang == "python3") return LangSpec{Family::Python, "#", false, true, false, true};
    if (lang == "sh" || lang == "bash" || lang == "shell" || lang == "zsh" || lang == "console" ||
        lang == "powershell" || lang == "ps1") {
        return LangSpec{Family::Shell, "#", false, false, false, true};
    }
    if (lang == "html" || lang == "htm" || lang == "xml" || lang == "svg" || lang == "vue" ||
        lang == "svelte" || lang == "xhtml") {
        return LangSpec{Family::Html};
    }
    if (lang == "css" || lang == "scss" || lang == "sass" || lang == "less") return LangSpec{Family::Css};
    if (lang == "json") return LangSpec{Family::Json};
    if (lang == "sql") return LangSpec{Family::Sql, "--", true};
    if (lang == "yaml" || lang == "yml" || lang == "toml" || lang == "ini" || lang == "conf") {
        return LangSpec{Family::Yaml, "#"};
    }
    return LangSpec{};
}

bool identStart(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_' || c == '$'; }
bool identChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '$'; }

std::string highlightCLike(std::string_view code, const LangSpec& spec, bool jsStyle) {
    const auto& keywords = jsStyle ? jsKeywords() : keywordsFor(Family::CLike);
    std::string out;
    const size_t n = code.size();
    size_t i = 0;
    while (i < n) {
        const char c = code[i];
        // comments
        if (spec.lineComment && c == spec.lineComment[0] && i + 1 < n && code[i + 1] == spec.lineComment[1]) {
            size_t end = code.find('\n', i);
            if (end == std::string_view::npos) end = n;
            appendSpan(out, "c", code.substr(i, end - i));
            i = end;
            continue;
        }
        if (spec.hashComment && c == '#' && (i == 0 || code[i - 1] == '\n')) {
            size_t end = code.find('\n', i);
            if (end == std::string_view::npos) end = n;
            appendSpan(out, "c", code.substr(i, end - i));
            i = end;
            continue;
        }
        if (spec.blockComment && c == '/' && i + 1 < n && code[i + 1] == '*') {
            size_t end = code.find("*/", i + 2);
            end = (end == std::string_view::npos) ? n : end + 2;
            appendSpan(out, "c", code.substr(i, end - i));
            i = end;
            continue;
        }
        // strings
        if (c == '"' || c == '\'' || (spec.templateStrings && c == '`')) {
            const char quote = c;
            size_t j = i + 1;
            bool closed = false;
            while (j < n) {
                if (code[j] == '\\' && j + 1 < n) {
                    j += 2;
                    continue;
                }
                if (code[j] == quote) {
                    ++j;
                    closed = true;
                    break;
                }
                if (code[j] == '\n' && quote != '`') break;
                ++j;
            }
            if (closed) {
                appendSpan(out, "s", code.substr(i, j - i));
                i = j;
                continue;
            }
        }
        // numbers
        if (std::isdigit(static_cast<unsigned char>(c)) &&
            (i == 0 || !identChar(code[i - 1]))) {
            size_t j = i;
            if (c == '0' && i + 1 < n && (code[i + 1] == 'x' || code[i + 1] == 'X' || code[i + 1] == 'b' ||
                                          code[i + 1] == 'o')) {
                j += 2;
                while (j < n && (std::isalnum(static_cast<unsigned char>(code[j])) || code[j] == '_')) ++j;
            } else {
                while (j < n && (std::isdigit(static_cast<unsigned char>(code[j])) || code[j] == '.' ||
                                 code[j] == '_' || code[j] == '\'')) {
                    if (code[j] == '.' && j + 1 < n && !std::isdigit(static_cast<unsigned char>(code[j + 1]))) break;
                    ++j;
                }
                if (j < n && (code[j] == 'u' || code[j] == 'U' || code[j] == 'l' || code[j] == 'L' ||
                              code[j] == 'f' || code[j] == 'F' || code[j] == 'i' || code[j] == 'n'))
                    ++j;
                // exponent
                if (j < n && (code[j] == 'e' || code[j] == 'E')) {
                    size_t k = j + 1;
                    if (k < n && (code[k] == '+' || code[k] == '-')) ++k;
                    if (k < n && std::isdigit(static_cast<unsigned char>(code[k]))) {
                        while (k < n && std::isdigit(static_cast<unsigned char>(code[k]))) ++k;
                        j = k;
                    }
                }
            }
            appendSpan(out, "m", code.substr(i, j - i));
            i = j;
            continue;
        }
        // identifiers / keywords
        if (identStart(c)) {
            size_t j = i;
            while (j < n && identChar(code[j])) ++j;
            const std::string word(code.substr(i, j - i));
            // function call / definition?
            size_t k = j;
            while (k < n && (code[k] == ' ' || code[k] == '\t')) ++k;
            // attribute-ish: Rust lifetime, decorators handled elsewhere
            if (keywords.count(word)) {
                appendSpan(out, "k", word);
            } else if (!word.empty() && std::isupper(static_cast<unsigned char>(word[0])) &&
                       word.find('_') == std::string::npos && word.size() > 1) {
                appendSpan(out, "t", word);
            } else if (k < n && code[k] == '(') {
                appendSpan(out, "f", word);
            } else {
                appendPlain(out, word);
            }
            i = j;
            continue;
        }
        // preprocessor
        if (c == '#' && i == 0 && spec.family == Family::CLike) {
            size_t end = code.find('\n', i);
            if (end == std::string_view::npos) end = n;
            appendSpan(out, "p", code.substr(i, end - i));
            i = end;
            continue;
        }
        appendPlain(out, std::string_view(&code[i], 1));
        ++i;
    }
    return out;
}

std::string highlightPython(std::string_view code) {
    std::string out;
    const size_t n = code.size();
    size_t i = 0;
    while (i < n) {
        const char c = code[i];
        if (c == '#') {
            size_t end = code.find('\n', i);
            if (end == std::string_view::npos) end = n;
            appendSpan(out, "c", code.substr(i, end - i));
            i = end;
            continue;
        }
        if ((c == '"' || c == '\'') && i + 2 < n && code[i + 1] == c && code[i + 2] == c) {
            const std::string_view delim = code.substr(i, 3);
            size_t end = code.find(delim, i + 3);
            end = (end == std::string_view::npos) ? n : end + 3;
            appendSpan(out, "s", code.substr(i, end - i));
            i = end;
            continue;
        }
        if (c == '"' || c == '\'') {
            size_t j = i + 1;
            while (j < n && code[j] != c) {
                if (code[j] == '\\' && j + 1 < n) ++j;
                if (code[j] == '\n') break;
                ++j;
            }
            if (j < n && code[j] == c) ++j;
            appendSpan(out, "s", code.substr(i, j - i));
            i = j;
            continue;
        }
        if (std::isdigit(static_cast<unsigned char>(c)) && (i == 0 || !identChar(code[i - 1]))) {
            size_t j = i;
            while (j < n && (std::isalnum(static_cast<unsigned char>(code[j])) || code[j] == '.' || code[j] == '_'))
                ++j;
            appendSpan(out, "m", code.substr(i, j - i));
            i = j;
            continue;
        }
        if (identStart(c)) {
            size_t j = i;
            while (j < n && identChar(code[j])) ++j;
            const std::string word(code.substr(i, j - i));
            size_t k = j;
            while (k < n && (code[k] == ' ' || code[k] == '\t')) ++k;
            if (keywordsFor(Family::Python).count(word)) {
                appendSpan(out, "k", word);
            } else if (k < n && code[k] == '(') {
                appendSpan(out, "f", word);
            } else {
                appendPlain(out, word);
            }
            i = j;
            continue;
        }
        appendPlain(out, std::string_view(&code[i], 1));
        ++i;
    }
    return out;
}

std::string highlightShell(std::string_view code) {
    std::string out;
    const size_t n = code.size();
    size_t i = 0;
    while (i < n) {
        const char c = code[i];
        if (c == '#' && (i == 0 || code[i - 1] == '\n' || code[i - 1] == ' ')) {
            size_t end = code.find('\n', i);
            if (end == std::string_view::npos) end = n;
            appendSpan(out, "c", code.substr(i, end - i));
            i = end;
            continue;
        }
        if (c == '\'' || c == '"') {
            size_t j = i + 1;
            while (j < n && code[j] != c) {
                if (c == '"' && code[j] == '\\' && j + 1 < n) ++j;
                ++j;
            }
            if (j < n) ++j;
            appendSpan(out, "s", code.substr(i, j - i));
            i = j;
            continue;
        }
        if (c == '$' && i + 1 < n && (identStart(code[i + 1]) || code[i + 1] == '{' || code[i + 1] == '(')) {
            size_t j = i + 1;
            if (code[j] == '{' || code[j] == '(') {
                const char open = code[j], close = (open == '{') ? '}' : ')';
                int depth = 1;
                ++j;
                while (j < n && depth > 0) {
                    if (code[j] == open) ++depth;
                    else if (code[j] == close) --depth;
                    ++j;
                }
            } else {
                while (j < n && (identChar(code[j]) || code[j] == '?' || code[j] == '@')) ++j;
            }
            appendSpan(out, "v", code.substr(i, j - i));
            i = j;
            continue;
        }
        if (identStart(c)) {
            size_t j = i;
            while (j < n && identChar(code[j])) ++j;
            const std::string word(code.substr(i, j - i));
            if (keywordsFor(Family::Shell).count(word)) {
                appendSpan(out, "k", word);
            } else {
                appendPlain(out, word);
            }
            i = j;
            continue;
        }
        if (std::isdigit(static_cast<unsigned char>(c))) {
            size_t j = i;
            while (j < n && std::isdigit(static_cast<unsigned char>(code[j]))) ++j;
            appendSpan(out, "m", code.substr(i, j - i));
            i = j;
            continue;
        }
        appendPlain(out, std::string_view(&code[i], 1));
        ++i;
    }
    return out;
}

std::string highlightHtml(std::string_view code) {
    std::string out;
    const size_t n = code.size();
    size_t i = 0;
    while (i < n) {
        if (code.compare(i, 4, "<!--") == 0) {
            size_t end = code.find("-->", i + 4);
            end = (end == std::string_view::npos) ? n : end + 3;
            appendSpan(out, "c", code.substr(i, end - i));
            i = end;
            continue;
        }
        if (code[i] == '<') {
            size_t end = code.find('>', i);
            if (end == std::string_view::npos) {
                appendPlain(out, code.substr(i));
                break;
            }
            size_t j = i + 1;
            std::string prefix;
            if (j < n && code[j] == '/') {
                prefix = "/";
                ++j;
            }
            size_t nameStart = j;
            while (j < n && (std::isalnum(static_cast<unsigned char>(code[j])) || code[j] == '-' || code[j] == ':'))
                ++j;
            const std::string_view name = code.substr(nameStart, j - nameStart);
            out += "&lt;";
            if (!prefix.empty()) appendPlain(out, "/");
            if (!name.empty()) appendSpan(out, "g", name);
            // attributes
            while (j < end) {
                if (std::isspace(static_cast<unsigned char>(code[j]))) {
                    out += code[j++];
                    continue;
                }
                size_t astart = j;
                while (j < end && (std::isalnum(static_cast<unsigned char>(code[j])) || code[j] == '-' ||
                                   code[j] == ':' || code[j] == '@' || code[j] == '.')) {
                    ++j;
                }
                if (j > astart) appendSpan(out, "a", code.substr(astart, j - astart));
                if (j < end && code[j] == '=') {
                    out += '=';
                    ++j;
                    if (j < end && (code[j] == '"' || code[j] == '\'')) {
                        const char q = code[j];
                        size_t k = j + 1;
                        while (k < end && code[k] != q) ++k;
                        if (k < end) ++k;
                        appendSpan(out, "s", code.substr(j, k - j));
                        j = k;
                    }
                }
                if (j == astart) out += code[j++];
            }
            out += "&gt;";
            i = end + 1;
            continue;
        }
        size_t next = code.find('<', i);
        if (next == std::string_view::npos) next = n;
        appendPlain(out, code.substr(i, next - i));
        i = next;
    }
    return out;
}

std::string highlightCss(std::string_view code) {
    std::string out;
    const size_t n = code.size();
    size_t i = 0;
    while (i < n) {
        if (code.compare(i, 2, "/*") == 0) {
            size_t end = code.find("*/", i + 2);
            end = (end == std::string_view::npos) ? n : end + 2;
            appendSpan(out, "c", code.substr(i, end - i));
            i = end;
            continue;
        }
        const char c = code[i];
        if (c == '"' || c == '\'') {
            size_t j = i + 1;
            while (j < n && code[j] != c && code[j] != '\n') ++j;
            if (j < n && code[j] == c) ++j;
            appendSpan(out, "s", code.substr(i, j - i));
            i = j;
            continue;
        }
        if (c == '@' && i + 1 < n && identStart(code[i + 1])) {
            size_t j = i + 1;
            while (j < n && (identChar(code[j]) || code[j] == '-')) ++j;
            appendSpan(out, "k", code.substr(i, j - i));
            i = j;
            continue;
        }
        if (c == '#' || c == '.') {
            size_t j = i + 1;
            while (j < n && (std::isalnum(static_cast<unsigned char>(code[j])) || code[j] == '-' || code[j] == '_'))
                ++j;
            if (j > i + 1) {
                appendSpan(out, "t", code.substr(i, j - i));
                i = j;
                continue;
            }
        }
        if (std::isalpha(static_cast<unsigned char>(c)) && (i == 0 || code[i - 1] == ' ' || code[i - 1] == '\n' ||
                                                           code[i - 1] == '\t' || code[i - 1] == '{' ||
                                                           code[i - 1] == ';')) {
            // property name before ':' or selector
            size_t j = i;
            while (j < n && (identChar(code[j]) || code[j] == '-' ||
                             (code[j] == ':' && (j + 1 >= n || code[j + 1] == ':'))))
                ++j;
            size_t k = j;
            while (k < n && std::isspace(static_cast<unsigned char>(code[k]))) ++k;
            if (k < n && code[k] == ':') {
                appendSpan(out, "a", code.substr(i, j - i));
                i = j;
                continue;
            }
        }
        if (std::isdigit(static_cast<unsigned char>(c))) {
            size_t j = i;
            while (j < n && (std::isalnum(static_cast<unsigned char>(code[j])) || code[j] == '.' || code[j] == '%'))
                ++j;
            appendSpan(out, "m", code.substr(i, j - i));
            i = j;
            continue;
        }
        appendPlain(out, std::string_view(&code[i], 1));
        ++i;
    }
    return out;
}

std::string highlightJson(std::string_view code) {
    std::string out;
    const size_t n = code.size();
    size_t i = 0;
    while (i < n) {
        const char c = code[i];
        if (c == '"') {
            size_t j = i + 1;
            while (j < n && code[j] != '"') {
                if (code[j] == '\\' && j + 1 < n) ++j;
                ++j;
            }
            if (j < n) ++j;
            size_t k = j;
            while (k < n && std::isspace(static_cast<unsigned char>(code[k]))) ++k;
            const bool isKey = (k < n && code[k] == ':');
            appendSpan(out, isKey ? "a" : "s", code.substr(i, j - i));
            i = j;
            continue;
        }
        if (std::isdigit(static_cast<unsigned char>(c)) || (c == '-' && i + 1 < n)) {
            size_t j = i + 1;
            while (j < n && (std::isdigit(static_cast<unsigned char>(code[j])) || code[j] == '.' ||
                             code[j] == 'e' || code[j] == 'E' || code[j] == '+' || code[j] == '-'))
                ++j;
            appendSpan(out, "m", code.substr(i, j - i));
            i = j;
            continue;
        }
        if (code.compare(i, 4, "true") == 0 || code.compare(i, 4, "null") == 0) {
            appendSpan(out, "k", code.substr(i, 4));
            i += 4;
            continue;
        }
        if (code.compare(i, 5, "false") == 0) {
            appendSpan(out, "k", code.substr(i, 5));
            i += 5;
            continue;
        }
        appendPlain(out, std::string_view(&code[i], 1));
        ++i;
    }
    return out;
}

std::string highlightSql(std::string_view code) {
    std::string out;
    const size_t n = code.size();
    size_t i = 0;
    while (i < n) {
        const char c = code[i];
        if (c == '-' && i + 1 < n && code[i + 1] == '-') {
            size_t end = code.find('\n', i);
            if (end == std::string_view::npos) end = n;
            appendSpan(out, "c", code.substr(i, end - i));
            i = end;
            continue;
        }
        if (c == '\'' || c == '"') {
            size_t j = i + 1;
            while (j < n && code[j] != c) ++j;
            if (j < n) ++j;
            appendSpan(out, "s", code.substr(i, j - i));
            i = j;
            continue;
        }
        if (identStart(c)) {
            size_t j = i;
            while (j < n && identChar(code[j])) ++j;
            const std::string word = toLower(code.substr(i, j - i));
            if (keywordsFor(Family::Sql).count(word)) {
                appendSpan(out, "k", code.substr(i, j - i));
            } else {
                appendPlain(out, code.substr(i, j - i));
            }
            i = j;
            continue;
        }
        if (std::isdigit(static_cast<unsigned char>(c))) {
            size_t j = i;
            while (j < n && (std::isdigit(static_cast<unsigned char>(code[j])) || code[j] == '.')) ++j;
            appendSpan(out, "m", code.substr(i, j - i));
            i = j;
            continue;
        }
        appendPlain(out, std::string_view(&code[i], 1));
        ++i;
    }
    return out;
}

std::string highlightYaml(std::string_view code) {
    std::string out;
    const size_t n = code.size();
    size_t i = 0;
    bool lineStart = true;
    while (i < n) {
        if (lineStart) {
            size_t j = i;
            while (j < n && (code[j] == ' ')) ++j;
            if (j < n && code[j] == '#') {
                size_t end = code.find('\n', i);
                if (end == std::string_view::npos) end = n;
                appendSpan(out, "c", code.substr(i, end - i));
                i = end;
                lineStart = false;
                continue;
            }
            size_t k = j;
            while (k < n && (std::isalnum(static_cast<unsigned char>(code[k])) || code[k] == '_' || code[k] == '-' ||
                             code[k] == '.'))
                ++k;
            size_t m = k;
            while (m < n && code[m] == ' ') ++m;
            if (k > j && m < n && code[m] == ':') {
                appendPlain(out, code.substr(i, j - i));
                appendSpan(out, "a", code.substr(j, k - j));
                out += ':';
                i = m + 1;
                lineStart = false;
                continue;
            }
        }
        const char c = code[i];
        if (c == '\n') {
            out += '\n';
            ++i;
            lineStart = true;
            continue;
        }
        if (c == '#') {
            size_t end = code.find('\n', i);
            if (end == std::string_view::npos) end = n;
            appendSpan(out, "c", code.substr(i, end - i));
            i = end;
            continue;
        }
        if (c == '"' || c == '\'') {
            size_t j = i + 1;
            while (j < n && code[j] != c && code[j] != '\n') ++j;
            if (j < n && code[j] == c) ++j;
            appendSpan(out, "s", code.substr(i, j - i));
            i = j;
            lineStart = false;
            continue;
        }
        if (std::isdigit(static_cast<unsigned char>(c))) {
            size_t j = i;
            while (j < n && (std::isdigit(static_cast<unsigned char>(code[j])) || code[j] == '.')) ++j;
            appendSpan(out, "m", code.substr(i, j - i));
            i = j;
            lineStart = false;
            continue;
        }
        appendPlain(out, std::string_view(&code[i], 1));
        ++i;
        lineStart = false;
    }
    return out;
}

}  // namespace

bool isHighlightLanguage(std::string_view language) {
    return specFor(language).family != Family::None;
}

std::string highlightCode(std::string_view code, std::string_view language) {
    const LangSpec spec = specFor(language);
    std::string lang = toLower(trim(language));
    switch (spec.family) {
        case Family::None: return htmlEscape(code);
        case Family::CLike:
            if (lang == "rust" || lang == "rs") {
                // Rust uses the C-like scanner but with Rust keywords.
                std::string out;
                const size_t n = code.size();
                size_t i = 0;
                while (i < n) {
                    const char c = code[i];
                    if (c == '/' && i + 1 < n && code[i + 1] == '/') {
                        size_t end = code.find('\n', i);
                        if (end == std::string_view::npos) end = n;
                        appendSpan(out, "c", code.substr(i, end - i));
                        i = end;
                        continue;
                    }
                    if (c == '\'' ) {
                        // char literal or lifetime
                        if (i + 2 < n && (code[i + 1] == '\\' || code[i + 2] == '\'')) {
                            size_t j = i + 1;
                            while (j < n && code[j] != '\'' && code[j] != '\n') ++j;
                            if (j < n && code[j] == '\'') ++j;
                            appendSpan(out, "s", code.substr(i, j - i));
                            i = j;
                            continue;
                        }
                    }
                    if (c == '"') {
                        size_t j = i + 1;
                        while (j < n && code[j] != '"') {
                            if (code[j] == '\\' && j + 1 < n) ++j;
                            ++j;
                        }
                        if (j < n) ++j;
                        appendSpan(out, "s", code.substr(i, j - i));
                        i = j;
                        continue;
                    }
                    if (std::isdigit(static_cast<unsigned char>(c)) && (i == 0 || !identChar(code[i - 1]))) {
                        size_t j = i;
                        while (j < n && (std::isalnum(static_cast<unsigned char>(code[j])) || code[j] == '.' ||
                                         code[j] == '_'))
                            ++j;
                        appendSpan(out, "m", code.substr(i, j - i));
                        i = j;
                        continue;
                    }
                    if (identStart(c)) {
                        size_t j = i;
                        while (j < n && identChar(code[j])) ++j;
                        const std::string word(code.substr(i, j - i));
                        size_t k = j;
                        while (k < n && code[k] == ' ') ++k;
                        if (rustKeywords().count(word)) appendSpan(out, "k", word);
                        else if (k < n && (code[k] == '(' || code[k] == '!')) appendSpan(out, "f", word);
                        else if (!word.empty() && std::isupper(static_cast<unsigned char>(word[0])) &&
                                 word.find('_') == std::string::npos)
                            appendSpan(out, "t", word);
                        else appendPlain(out, word);
                        i = j;
                        continue;
                    }
                    appendPlain(out, std::string_view(&code[i], 1));
                    ++i;
                }
                return out;
            }
            if (lang == "go" || lang == "golang") {
                std::string out;
                const size_t n = code.size();
                size_t i = 0;
                while (i < n) {
                    const char c = code[i];
                    if (c == '/' && i + 1 < n && code[i + 1] == '/') {
                        size_t end = code.find('\n', i);
                        if (end == std::string_view::npos) end = n;
                        appendSpan(out, "c", code.substr(i, end - i));
                        i = end;
                        continue;
                    }
                    if (c == '"' || c == '\'' || c == '`') {
                        size_t j = i + 1;
                        while (j < n && code[j] != c) {
                            if (c == '"' && code[j] == '\\' && j + 1 < n) ++j;
                            ++j;
                        }
                        if (j < n) ++j;
                        appendSpan(out, "s", code.substr(i, j - i));
                        i = j;
                        continue;
                    }
                    if (std::isdigit(static_cast<unsigned char>(c)) && (i == 0 || !identChar(code[i - 1]))) {
                        size_t j = i;
                        while (j < n && (std::isalnum(static_cast<unsigned char>(code[j])) || code[j] == '.' ||
                                         code[j] == '_'))
                            ++j;
                        appendSpan(out, "m", code.substr(i, j - i));
                        i = j;
                        continue;
                    }
                    if (identStart(c)) {
                        size_t j = i;
                        while (j < n && identChar(code[j])) ++j;
                        const std::string word(code.substr(i, j - i));
                        size_t k = j;
                        while (k < n && code[k] == ' ') ++k;
                        if (keywordsFor(Family::CLike).count(word)) appendSpan(out, "k", word);
                        else if (k < n && code[k] == '(') appendSpan(out, "f", word);
                        else if (!word.empty() && std::isupper(static_cast<unsigned char>(word[0])) &&
                                 word.find('_') == std::string::npos)
                            appendSpan(out, "t", word);
                        else appendPlain(out, word);
                        i = j;
                        continue;
                    }
                    appendPlain(out, std::string_view(&code[i], 1));
                    ++i;
                }
                return out;
            }
            return highlightCLike(code, spec, lang == "js" || lang == "javascript" || lang == "ts" ||
                                                     lang == "typescript" || lang == "jsx" || lang == "tsx" ||
                                                     lang == "mjs" || lang == "cjs" || lang == "json5");
        case Family::Python: return highlightPython(code);
        case Family::Shell: return highlightShell(code);
        case Family::Html: return highlightHtml(code);
        case Family::Css: return highlightCss(code);
        case Family::Json: return highlightJson(code);
        case Family::Sql: return highlightSql(code);
        case Family::Yaml: return highlightYaml(code);
    }
    return htmlEscape(code);
}

}  // namespace sg
