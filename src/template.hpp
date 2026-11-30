// A small logic-less template engine (Mustache-flavoured) with filters,
// partials, context stacks and layout inheritance.
#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include "value.hpp"

namespace sg {

struct TplNode {
    enum class Kind { Text, Var, Section, Inverted, Partial };
    Kind kind = Kind::Text;
    std::string text;                  // Text
    std::string name;                  // Var / Section lookup path
    std::vector<std::string> filters;  // e.g. {"date:%Y", "upper"}
    std::vector<TplNode> children;     // Section / Inverted body
    std::string partial;               // Partial name
};

class TemplateEngine {
public:
    // Loads every template file under `dir`, keyed by relative path.
    void loadDirectory(const std::string& utf8Dir);

    void add(const std::string& name, const std::string& source);
    bool has(const std::string& name) const;

    // Renders a page template, then wraps it in each layout in order. Every
    // layout receives the previous step's output as `content`.
    std::string render(const std::string& name, const Value& context,
                       const std::vector<std::string>& layoutChain = {}) const;

    // Same, but with a stack of bindings: the first frame wins, so shared
    // data (site, all pages) never needs to be copied per page.
    std::string renderStack(const std::string& name, const std::vector<const Value*>& bindings,
                            const std::vector<std::string>& layoutChain = {}) const;

    std::string renderString(const std::string& source, const Value& context) const;

    std::string layoutOf(const std::string& name) const;
    // True when `name`, its layouts, or any partial it reaches contains `needle`.
    bool references(const std::string& name, const std::string& needle) const;
    std::vector<std::string> names() const;

private:
    struct Tpl {
        std::vector<TplNode> nodes;
        std::string layout;
    };

    const Tpl* find(const std::string& name) const;
    bool references(const std::string& name, const std::string& needle,
                    std::set<std::string>& visited) const;
    std::string renderNodes(const std::vector<TplNode>& nodes, std::vector<const Value*>& stack,
                            int depth) const;

    std::map<std::string, Tpl> templates_;
};

}  // namespace sg
