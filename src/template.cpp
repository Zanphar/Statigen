#include "template.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>

#include "common.hpp"

namespace sg {
namespace {

std::pair<std::string, std::string> splitFilter(const std::string& f) {
    const size_t colon = f.find(':');
    if (colon == std::string::npos) return {toLower(trim(f)), ""};
    std::string arg = trim(f.substr(colon + 1));
    if (arg.size() >= 2 && ((arg.front() == '"' && arg.back() == '"') ||
                            (arg.front() == '\'' && arg.back() == '\'')))
        arg = arg.substr(1, arg.size() - 2);
    return {toLower(trim(f.substr(0, colon))), arg};
}

struct Expr {
    std::string name;
    std::vector<std::string> filters;
};

Expr parseExpr(std::string_view raw) {
    Expr e;
    const std::string s = trim(raw);
    const size_t bar = s.find('|');
    e.name = trim(bar == std::string::npos ? s : s.substr(0, bar));
    size_t pos = bar;
    while (pos != std::string::npos) {
        const size_t next = s.find('|', pos + 1);
        const std::string part =
            trim(s.substr(pos + 1, next == std::string::npos ? std::string::npos : next - pos - 1));
        if (!part.empty()) e.filters.push_back(part);
        pos = next;
    }
    return e;
}

std::string filterValue(const Value& value, const std::string& expr) {
    auto [name, arg] = splitFilter(expr);

    if (name == "upper" || name == "uppercase") return toUpper(value.str());
    if (name == "lower" || name == "lowercase") return toLower(value.str());
    if (name == "capitalize") {
        std::string s = toLower(value.str());
        if (!s.empty()) s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
        return s;
    }
    if (name == "title") {
        std::string s = toLower(value.str());
        bool start = true;
        for (char& c : s) {
            if (std::isspace(static_cast<unsigned char>(c))) {
                start = true;
            } else if (start) {
                c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                start = false;
            }
        }
        return s;
    }
    if (name == "trim") return trim(value.str());
    if (name == "slug" || name == "slugify") return slugify(value.str());
    if (name == "escape" || name == "html") return htmlEscape(value.str());
    if (name == "urlencode") return urlEncode(value.str());
    if (name == "length" || name == "size" || name == "count") return std::to_string(value.size());
    if (name == "default") return value.truthy() ? value.str() : arg;
    if (name == "first") {
        if (value.isArray() && !value.items().empty()) return value.items().front().str();
        return value.str();
    }
    if (name == "last") {
        if (value.isArray() && !value.items().empty()) return value.items().back().str();
        return value.str();
    }
    if (name == "join") {
        if (!value.isArray()) return value.str();
        const std::string sep = arg.empty() ? ", " : arg;
        std::string out;
        for (size_t i = 0; i < value.items().size(); ++i) {
            if (i) out += sep;
            out += value.items()[i].str();
        }
        return out;
    }
    if (name == "truncate" || name == "excerpt") {
        const size_t limit = arg.empty() ? 160 : static_cast<size_t>(std::atoi(arg.c_str()));
        const std::string text = decodeEntities(stripTags(value.str()));
        if (text.size() <= limit) return text;
        size_t cut = text.rfind(' ', limit);
        if (cut == std::string::npos || cut < limit / 2) cut = limit;
        std::string out = trimRight(text.substr(0, cut));
        if (!out.empty() && (out.back() == ',' || out.back() == '.')) out.pop_back();
        return out + "\xE2\x80\xA6";
    }
    if (name == "words") {
        const std::string text = decodeEntities(stripTags(value.str()));
        return std::to_string(splitWhitespace(text).size());
    }
    if (name == "strip" || name == "striptags") return stripTags(value.str());
    if (name == "date") {
        const std::string fallback = arg.empty() ? std::string("MMMM D, YYYY") : arg;
        if (value.isObject()) {
            const Value* iso = value.get("iso");
            const Value* raw = value.get("raw");
            const DateTime dt = parseDate(iso ? iso->str() : (raw ? raw->str() : value.getString("date")));
            return dt.valid ? formatDate(dt, fallback) : value.getString("date");
        }
        const DateTime dt = parseDate(value.str());
        return dt.valid ? formatDate(dt, fallback) : value.str();
    }
    if (name == "number" || name == "int") return std::to_string(value.integer());
    if (name == "plus" || name == "add") return std::to_string(value.integer() + std::atoll(arg.c_str()));
    if (name == "reverse") {
        if (value.isArray()) {
            std::string out;
            const auto& items = value.items();
            for (size_t i = items.size(); i > 0; --i) {
                if (!out.empty()) out += ", ";
                out += items[i - 1].str();
            }
            return out;
        }
        std::string s = value.str();
        std::reverse(s.begin(), s.end());
        return s;
    }
    if (name == "replace") {
        const size_t comma = arg.find(',');
        if (comma == std::string::npos) return value.str();
        return replaceAll(value.str(), trim(arg.substr(0, comma)), trim(arg.substr(comma + 1)));
    }
    return value.str();
}

std::string applyFilters(const Value& value, const std::vector<std::string>& filters) {
    bool safe = false;
    std::string out = value.str();
    bool first = true;
    for (const auto& f : filters) {
        const auto [name, arg] = splitFilter(f);
        (void)arg;
        if (name == "safe" || name == "raw") {
            safe = true;
            continue;
        }
        out = first ? filterValue(value, f) : filterValue(Value(out), f);
        first = false;
    }
    return safe ? out : htmlEscape(out);
}

std::string extractLayoutDirective(const std::string& source) {
    const std::string t = trimLeft(source);
    if (!t.starts_with("{{!")) return {};
    const size_t end = t.find("}}");
    if (end == std::string::npos) return {};
    const std::string body = trim(t.substr(3, end - 3));
    const size_t colon = body.find(':');
    if (colon == std::string::npos) return {};
    if (toLower(trim(body.substr(0, colon))) != "layout") return {};
    std::string name = trim(body.substr(colon + 1));
    if (name.size() >= 2 && ((name.front() == '"' && name.back() == '"') ||
                             (name.front() == '\'' && name.back() == '\'')))
        name = name.substr(1, name.size() - 2);
    return name;
}

std::string stripLayoutDirective(const std::string& source) {
    const std::string t = trimLeft(source);
    if (!t.starts_with("{{!")) return source;
    const size_t end = t.find("}}");
    if (end == std::string::npos) return source;
    const std::string body = trim(t.substr(3, end - 3));
    const size_t colon = body.find(':');
    if (colon == std::string::npos) return source;
    if (toLower(trim(body.substr(0, colon))) != "layout") return source;
    return t.substr(end + 2);
}

std::vector<TplNode> parseNodes(const std::string& src, size_t& i, std::string_view stopTag, bool& closed) {
    std::vector<TplNode> nodes;
    closed = false;
    while (i < src.size()) {
        if (src.compare(i, 2, "{{") != 0) {
            const size_t next = src.find("{{", i);
            const size_t end = (next == std::string::npos) ? src.size() : next;
            TplNode n;
            n.kind = TplNode::Kind::Text;
            n.text = src.substr(i, end - i);
            nodes.push_back(std::move(n));
            i = end;
            continue;
        }
        if (src.compare(i, 3, "{{!") == 0) {
            const size_t end = src.find("}}", i + 3);
            if (end == std::string::npos) break;
            i = end + 2;
            continue;
        }
        if (src.compare(i, 3, "{{#") == 0 || src.compare(i, 3, "{{^") == 0) {
            const bool inverted = src[i + 2] == '^';
            const size_t end = src.find("}}", i + 3);
            if (end == std::string::npos) break;
            const Expr expr = parseExpr(src.substr(i + 3, end - i - 3));
            i = end + 2;
            TplNode section;
            section.kind = inverted ? TplNode::Kind::Inverted : TplNode::Kind::Section;
            section.name = expr.name;
            section.filters = expr.filters;
            bool innerClosed = false;
            section.children = parseNodes(src, i, expr.name, innerClosed);
            nodes.push_back(std::move(section));
            continue;
        }
        if (src.compare(i, 3, "{{/") == 0) {
            const size_t end = src.find("}}", i + 3);
            if (end == std::string::npos) break;
            const std::string name = trim(src.substr(i + 3, end - i - 3));
            i = end + 2;
            if (!stopTag.empty() && name == stopTag) {
                closed = true;
                return nodes;
            }
            continue;
        }
        if (src.compare(i, 3, "{{>") == 0) {
            const size_t end = src.find("}}", i + 3);
            if (end == std::string::npos) break;
            TplNode p;
            p.kind = TplNode::Kind::Partial;
            p.partial = trim(src.substr(i + 3, end - i - 3));
            i = end + 2;
            nodes.push_back(std::move(p));
            continue;
        }
        if (src.compare(i, 3, "{{{") == 0) {
            const size_t close = src.find("}}}", i + 3);
            if (close == std::string::npos) break;
            TplNode v;
            v.kind = TplNode::Kind::Var;
            v.name = trim(src.substr(i + 3, close - i - 3));
            v.filters.push_back("safe");
            i = close + 3;
            nodes.push_back(std::move(v));
            continue;
        }
        if (src.compare(i, 3, "{{&") == 0) {
            const size_t end = src.find("}}", i + 3);
            if (end == std::string::npos) break;
            TplNode v;
            v.kind = TplNode::Kind::Var;
            v.name = trim(src.substr(i + 3, end - i - 3));
            v.filters.push_back("safe");
            i = end + 2;
            nodes.push_back(std::move(v));
            continue;
        }
        {
            const size_t end = src.find("}}", i + 2);
            if (end == std::string::npos) break;
            const Expr expr = parseExpr(src.substr(i + 2, end - i - 2));
            TplNode v;
            v.kind = TplNode::Kind::Var;
            v.name = expr.name;
            v.filters = expr.filters;
            i = end + 2;
            nodes.push_back(std::move(v));
            continue;
        }
    }
    return nodes;
}

}  // namespace

// ------------------------------------------------------------------- engine
void TemplateEngine::add(const std::string& name, const std::string& source) {
    Tpl t;
    t.layout = extractLayoutDirective(source);
    const std::string body = t.layout.empty() ? source : stripLayoutDirective(source);
    size_t i = 0;
    bool closed = false;
    t.nodes = parseNodes(body, i, {}, closed);
    templates_[name] = std::move(t);
}

void TemplateEngine::loadDirectory(const std::string& utf8Dir) {
    const fs::path dir = toPath(utf8Dir);
    if (!isDirectory(dir)) return;
    for (const auto& p : listFilesRecursive(dir)) {
        const std::string ext = toLower(toUtf8(p.extension()));
        if (ext != ".html" && ext != ".htm" && ext != ".mustache" && ext != ".tpl" && ext != ".xml" &&
            ext != ".txt" && ext != ".svg")
            continue;
        const fs::path rel = fs::relative(p, dir);
        std::string name = toUtf8(rel);
        std::replace(name.begin(), name.end(), '\\', '/');
        add(name, readFile(p));
    }
}

bool TemplateEngine::has(const std::string& name) const { return find(name) != nullptr; }

const TemplateEngine::Tpl* TemplateEngine::find(const std::string& nameIn) const {
    std::string name = trim(nameIn);
    if (name.empty()) return nullptr;
    auto it = templates_.find(name);
    if (it != templates_.end()) return &it->second;
    it = templates_.find(name + ".html");
    if (it != templates_.end()) return &it->second;
    for (const auto& kv : templates_) {
        const size_t slash = kv.first.find_last_of('/');
        if (slash != std::string::npos && kv.first.substr(slash + 1) == name) return &kv.second;
        if (slash != std::string::npos && kv.first.substr(slash + 1) == name + ".html") return &kv.second;
    }
    return nullptr;
}

std::string TemplateEngine::layoutOf(const std::string& name) const {
    const Tpl* t = find(name);
    return t ? t->layout : std::string();
}

bool TemplateEngine::references(const std::string& name, const std::string& needle) const {
    std::set<std::string> visited;
    return references(name, needle, visited);
}

bool TemplateEngine::references(const std::string& name, const std::string& needle,
                                std::set<std::string>& visited) const {
    if (needle.empty() || !visited.insert(name).second) return false;
    const Tpl* tpl = find(name);
    if (!tpl) return false;

    if (!tpl->layout.empty() && references(tpl->layout, needle, visited)) return true;

    std::function<bool(const std::vector<TplNode>&)> scan =
        [&](const std::vector<TplNode>& nodes) -> bool {
        for (const auto& node : nodes) {
            if (node.kind == TplNode::Kind::Text && node.text.find(needle) != std::string::npos) {
                return true;
            }
            if (node.kind == TplNode::Kind::Partial) {
                std::string partial = node.partial;
                if (partial.size() >= 2 && ((partial.front() == '"' && partial.back() == '"') ||
                                            (partial.front() == '\'' && partial.back() == '\''))) {
                    partial = partial.substr(1, partial.size() - 2);
                }
                if (references(partial, needle, visited)) return true;
            }
            if (!node.children.empty() && scan(node.children)) return true;
        }
        return false;
    };
    return scan(tpl->nodes);
}

std::vector<std::string> TemplateEngine::names() const {
    std::vector<std::string> out;
    for (const auto& kv : templates_) out.push_back(kv.first);
    return out;
}

std::string TemplateEngine::renderNodes(const std::vector<TplNode>& nodes, std::vector<const Value*>& stack,
                                        int depth) const {
    std::string out;
    if (depth > 24) return out;

    auto resolve = [&](const std::string& path) -> const Value* {
        if (path.empty()) return nullptr;
        if (path == "." || path == "this") return stack.empty() ? nullptr : stack.back();
        size_t dot = path.find('.');
        const std::string head = (dot == std::string::npos) ? path : path.substr(0, dot);
        const Value* cur = nullptr;
        for (auto it = stack.rbegin(); it != stack.rend(); ++it) {
            const Value* found = (*it)->get(head);
            if (found) {
                cur = found;
                break;
            }
        }
        if (!cur) return nullptr;
        size_t start = (dot == std::string::npos) ? path.size() : dot + 1;
        while (start < path.size()) {
            const size_t next = path.find('.', start);
            const std::string part = path.substr(start, next == std::string::npos ? std::string::npos : next - start);
            if (!part.empty()) {
                cur = cur->get(part);
                if (!cur) return nullptr;
            }
            if (next == std::string::npos) break;
            start = next + 1;
        }
        return cur;
    };

    for (const auto& node : nodes) {
        switch (node.kind) {
            case TplNode::Kind::Text:
                out += node.text;
                break;

            case TplNode::Kind::Var: {
                const Value* v = resolve(node.name);
                // Rendered HTML is inserted verbatim, never escaped.
                const bool rawName = node.filters.empty() &&
                                     (node.name == "content" || node.name == "toc" ||
                                      endsWith(node.name, ".content") || endsWith(node.name, ".toc"));
                if (rawName) {
                    if (v) out += v->str();
                    break;
                }
                if (!v) {
                    if (!node.filters.empty()) {
                        bool hasDefault = false;
                        for (const auto& f : node.filters)
                            if (toLower(trim(f.substr(0, f.find(':')))) == "default") hasDefault = true;
                        if (hasDefault) out += applyFilters(Value(), node.filters);
                    }
                    break;
                }
                if (node.filters.empty()) {
                    out += htmlEscape(v->str());
                } else {
                    out += applyFilters(*v, node.filters);
                }
                break;
            }

            case TplNode::Kind::Section: {
                const Value* v = resolve(node.name);
                if (!v) break;
                if (v->isArray()) {
                    for (const auto& item : v->items()) {
                        stack.push_back(&item);
                        out += renderNodes(node.children, stack, depth + 1);
                        stack.pop_back();
                    }
                } else if (v->isObject()) {
                    stack.push_back(v);
                    out += renderNodes(node.children, stack, depth + 1);
                    stack.pop_back();
                } else if (v->truthy()) {
                    stack.push_back(v);
                    out += renderNodes(node.children, stack, depth + 1);
                    stack.pop_back();
                }
                break;
            }

            case TplNode::Kind::Inverted: {
                const Value* v = resolve(node.name);
                if (!v || !v->truthy()) out += renderNodes(node.children, stack, depth + 1);
                break;
            }

            case TplNode::Kind::Partial: {
                std::string name = node.partial;
                if (name.size() >= 2 && ((name.front() == '"' && name.back() == '"') ||
                                         (name.front() == '\'' && name.back() == '\'')))
                    name = name.substr(1, name.size() - 2);
                const Tpl* partial = find(name);
                if (partial) out += renderNodes(partial->nodes, stack, depth + 1);
                break;
            }
        }
    }
    return out;
}

std::string TemplateEngine::render(const std::string& name, const Value& context,
                                   const std::vector<std::string>& layoutChain) const {
    return renderStack(name, {&context}, layoutChain);
}

std::string TemplateEngine::renderStack(const std::string& name,
                                        const std::vector<const Value*>& bindings,
                                        const std::vector<std::string>& layoutChain) const {
    const Tpl* tpl = find(name);
    if (!tpl) return {};

    std::vector<const Value*> stack(bindings.begin(), bindings.end());
    std::string html = renderNodes(tpl->nodes, stack, 0);

    std::vector<std::string> chain = layoutChain;
    if (!tpl->layout.empty()) {
        bool seen = false;
        for (const auto& l : chain)
            if (l == tpl->layout) seen = true;
        if (!seen) chain.push_back(tpl->layout);
    }

    for (const auto& layoutName : chain) {
        const Tpl* layout = find(layoutName);
        if (!layout) break;
        Value overlay = Value::object();
        overlay.set("content", html);
        std::vector<const Value*> lstack;
        lstack.push_back(&overlay);
        for (const Value* binding : bindings) {
            if (binding) lstack.push_back(binding);
        }
        html = renderNodes(layout->nodes, lstack, 0);
    }
    return html;
}

std::string TemplateEngine::renderString(const std::string& source, const Value& context) const {
    size_t i = 0;
    bool closed = false;
    std::vector<TplNode> nodes = parseNodes(stripLayoutDirective(source), i, {}, closed);
    Value ctx = context;
    std::vector<const Value*> stack{&ctx};
    return renderNodes(nodes, stack, 0);
}

}  // namespace sg
