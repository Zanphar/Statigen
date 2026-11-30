// Unit tests for the Markdown renderer and helpers.
#include <algorithm>
#include <iostream>
#include <string>

#include "../src/common.hpp"
#include "../src/config.hpp"
#include "../src/highlight.hpp"
#include "../src/markdown.hpp"
#include "../src/template.hpp"

namespace {
int failures = 0;

void expectEq(const std::string& what, const std::string& got, const std::string& want) {
    if (got != want) {
        std::cout << "FAIL: " << what << "\n--- got ---\n" << got << "\n--- want ---\n" << want << "\n\n";
        ++failures;
    }
}

void expectContains(const std::string& what, const std::string& got, const std::string& needle) {
    if (got.find(needle) == std::string::npos) {
        std::cout << "FAIL: " << what << " (missing `" << needle << "`)\n--- got ---\n" << got << "\n\n";
        ++failures;
    }
}

void expectTrue(const std::string& what, bool cond) {
    if (!cond) {
        std::cout << "FAIL: " << what << "\n";
        ++failures;
    }
}
}  // namespace

int main() {
    using namespace sg;

    // ---------------------------------------------------------------- strings
    expectEq("trim", trim("  hi \n"), "hi");
    expectEq("slugify", slugify("Hello, World! (2026)"), "hello-world-2026");
    expectEq("slugify accents", slugify("Café Olé"), "café-olé");
    expectEq("escape", htmlEscape("<a href=\"x\">&"), "&lt;a href=&quot;x&quot;&gt;&amp;");
    expectEq("urlEncode", urlEncode("/a b/c"), "/a%20b/c");

    // ------------------------------------------------------------------ dates
    {
        const DateTime d = parseDate("2026-01-05");
        expectTrue("date valid", d.valid);
        expectEq("date day", dateDay(d), "2026-01-05");
        expectEq("date format tokens", formatDate(d, "DD MMMM YYYY"), "05 January 2026");
        expectEq("date strftime", formatDate(d, "%Y-%m-%d"), "2026-01-05");
        expectEq("date iso", dateISO(d), "2026-01-05T00:00:00Z");
        expectTrue("invalid date", !parseDate("2026-13-40").valid);
    }

    // -------------------------------------------------------------- markdown
    {
        const auto r = renderMarkdown("# Title\n\nHello *world* and **bold** and `code`.\n");
        expectContains("h1", r.html, "<h1 id=\"title\">Title</h1>");
        expectContains("em", r.html, "<em>world</em>");
        expectContains("strong", r.html, "<strong>bold</strong>");
        expectContains("code", r.html, "<code>code</code>");
    }
    {
        const auto r = renderMarkdown("## A\n### B\n## C\n");
        expectEq("toc count", std::to_string(r.headings.size()), "3");
        expectContains("toc link", r.toc, "href=\"#a\"");
        expectContains("toc level class", r.toc, "toc-l3");
    }
    {
        const auto r = renderMarkdown("- one\n- two\n  - nested\n- three\n");
        expectContains("ul", r.html, "<ul>");
        expectContains("nested", r.html, "<ul>\n<li>nested</li>\n</ul>");
    }
    {
        const auto r = renderMarkdown("1. one\n2. two\n");
        expectContains("ol", r.html, "<ol>");
        expectContains("ol item 1", r.html, "<li>one</li>");
        expectContains("ol item 2", r.html, "<li>two</li>");
    }
    {
        const auto r = renderMarkdown("- [x] done\n- [ ] todo\n");
        expectContains("task checked", r.html, "type=\"checkbox\" checked");
        expectContains("task unchecked", r.html, "type=\"checkbox\" disabled");
        expectContains("task list class", r.html, "class=\"task-list\"");
    }
    {
        const auto r = renderMarkdown("| a | b |\n|---|:-:|\n| 1 | 2 |\n");
        expectContains("table", r.html, "<table>");
        expectContains("thead", r.html, "<th>a</th>");
        expectContains("center align", r.html, "text-align:center");
        expectContains("cell", r.html, "<td>1</td>");
    }
    {
        const auto r = renderMarkdown("```cpp\nint main() { return 0; }\n```\n");
        expectContains("fence lang", r.html, "class=\"language-cpp\"");
        expectContains("highlight kw", r.html, "class=\"k\">int</span>");
    }
    {
        const auto r = renderMarkdown("> quoted **text**\n");
        expectContains("quote", r.html, "<blockquote>");
        expectContains("quote strong", r.html, "<strong>text</strong>");
    }
    {
        const auto r = renderMarkdown("A [link](https://x.dev \"title\") and ![alt](img.png).\n");
        expectContains("link", r.html, "<a href=\"https://x.dev\" title=\"title\">link</a>");
        expectContains("image", r.html, "<img src=\"img.png\" alt=\"alt\"");
    }
    {
        const auto r = renderMarkdown("A [ref][1].\n\n[1]: https://ref.dev \"T\"\n");
        expectContains("ref link", r.html, "<a href=\"https://ref.dev\" title=\"T\">ref</a>");
        expectTrue("ref defs removed", r.html.find("[1]:") == std::string::npos);
    }
    {
        const auto r = renderMarkdown("Text with note.[^a]\n\n[^a]: The note.\n");
        expectContains("fn ref", r.html, "class=\"fn-ref\"");
        expectContains("fn body", r.html, "The note.");
    }
    {
        const auto r = renderMarkdown("Setext\n======\n\nSub\n---\n");
        expectContains("setext h1", r.html, "<h1 id=\"setext\">Setext</h1>");
        expectContains("setext h2", r.html, "<h2 id=\"sub\">Sub</h2>");
    }
    {
        const auto r = renderMarkdown("---\n");
        expectEq("hr", r.html, "<hr>\n");
    }
    {
        const auto r = renderMarkdown("Some <span class=\"x\">raw</span> html\n");
        expectContains("raw html", r.html, "<span class=\"x\">raw</span>");
    }
    {
        const auto r = renderMarkdown("<div class=\"note\">\ninner\n</div>\n");
        expectContains("html block", r.html, "<div class=\"note\">");
    }
    {
        const auto r = renderMarkdown("Quotes: \"hi\" and it's fine -- really...\n");
        expectContains("smart quotes", r.html, "&ldquo;hi&rdquo;");
        expectContains("apostrophe", r.html, "it&rsquo;s");
        expectContains("en dash", r.html, "&ndash;");
        expectContains("ellipsis", r.html, "&hellip;");
    }
    {
        const auto r = renderMarkdown("Hello :-) :D ;-) :P :smile: :heart: <3\n");
        expectContains("emoticon smile", r.html, "🙂");
        expectContains("emoticon grin", r.html, "😄");
        expectContains("emoticon wink", r.html, "😉");
        expectContains("emoticon tongue", r.html, "😛");
        expectContains("shortcode smile", r.html, "😄");
        expectContains("shortcode heart", r.html, "❤️");
        expectContains("emoticon heart", r.html, "❤️");
    }
    {
        const auto r = renderMarkdown("`:-)` and :smile: inside text.\n");
        expectContains("emoji code untouched", r.html, "<code>:-)</code>");
        expectContains("emoji outside code", r.html, "😄");
    }
    {
        const auto r = renderMarkdown("```\n:smile: :-)\n```\n");
        expectContains("emoji fence untouched", r.html, ":smile: :-)");
        expectTrue("no emoji in fence", r.html.find("😄") == std::string::npos &&
                                       r.html.find("🙂") == std::string::npos);
    }
    {
        const auto r = renderMarkdown("Visit https://example.com/:smile: and [site](https://example.com/:-))\n");
        expectContains("emoji url untouched", r.html, "https://example.com/:smile");
        expectContains("emoticon link untouched", r.html, "https://example.com/:-");
        expectTrue("no emoji in link", r.html.find("example.com/😄") == std::string::npos &&
                                         r.html.find("example.com/🙂") == std::string::npos);
    }
    {
        MdOptions options;
        options.emoji = false;
        const auto r = renderMarkdown("Hello :-) and :heart:\n", options);
        expectTrue("emoji disabled", r.html.find("🙂") == std::string::npos &&
                                        r.html.find("❤️") == std::string::npos);
    }
    {
        const auto r = renderMarkdown("Escaped \\:-) and a time 12:30.\n");
        expectContains("escaped emoticon", r.html, ":-)");
        expectContains("time untouched", r.html, "12:30");
    }
    {
        const auto r = renderMarkdown("Snake_case_name and 2 * 3 * 4 stay put.\n");
        expectContains("intraword underscore", r.html, "Snake_case_name");
        expectTrue("no accidental em", r.html.find("<em>") == std::string::npos);
    }
    {
        const auto r = renderMarkdown("Visit https://example.com/a_b for info.\n");
        expectContains("bare autolink", r.html, "<a href=\"https://example.com/a_b\">https://example.com/a_b</a>");
    }
    {
        const auto r = renderMarkdown("## Dup\n## Dup\n");
        expectContains("dedupe ids", r.html, "id=\"dup-2\"");
    }
    {
        const auto r = renderMarkdown("word count here please\n");
        expectEq("word count", std::to_string(r.words), "4");
    }
    {
        const auto r = renderMarkdown("A paragraph\nspanning lines\n\nAnother.\n");
        expectContains("soft break", r.html, "A paragraph\nspanning lines");
        expectContains("two paragraphs", r.html, "<p>Another.</p>");
    }
    {
        const auto r = renderMarkdown("line one  \nline two\n");
        expectContains("hard break", r.html, "line one<br>");
    }

    // -------------------------------------------------------------- highlight
    {
        expectContains("py def", highlightCode("def f(x):\n    return x\n", "python"),
                       "class=\"k\">def</span>");
        expectContains("js string", highlightCode("const a = \"x\";\n", "js"), "class=\"s\">&quot;x&quot;</span>");
        expectContains("html tag", highlightCode("<div id=\"a\">x</div>", "html"), "class=\"g\">div</span>");
        expectContains("escapes", highlightCode("a < b", "c"), "a &lt; b");
    }

    // ------------------------------------------------------------------ misc
    {
        expectEq("minify", minifyHtml("<p>a</p>\n\n<p>b</p>"), "<p>a</p><p>b</p>");
        expectTrue("minify keeps pre", minifyHtml("<pre>a   b</pre>").find("a   b") != std::string::npos);
        expectEq("pretty indents blocks", prettyHtml("<div><p>Hi <b>there</b>!</p></div>"),
                 "<div>\n  <p>Hi <b>there</b>!</p>\n</div>\n");
        expectEq("pretty keeps inline spacing", prettyHtml("<p>a <b>b</b> c</p>"),
                 "<p>a <b>b</b> c</p>\n");
        expectTrue("pretty keeps script body",
                   prettyHtml("<div><script>if (a < b) { x(); }</script></div>")
                           .find("if (a < b) { x(); }") != std::string::npos);
        expectTrue("pretty keeps pre whitespace",
                   prettyHtml("<div><pre>a  b\n  c</pre></div>").find("a  b\n  c") !=
                       std::string::npos);
        expectEq("pretty drops blank lines", prettyHtml("<p>a</p>\n\n<p>b</p>"),
                 "<p>a</p>\n<p>b</p>\n");
        expectEq("stripTags", stripTags("<p>Hi <b>there</b></p>"), "Hi there");
    }

    // --------------------------------------------------------------- templates
    {
        TemplateEngine e;
        e.add("greet.html", "<p>{{ name | upper }}</p>");
        Value ctx = Value::object();
        ctx.set("name", "buffy");
        expectEq("template var+filter", e.render("greet.html", ctx), "<p>BUFFY</p>");
    }
    {
        TemplateEngine e;
        e.add("list.html", "<ul>{{#items}}<li>{{ title }}</li>{{/items}}</ul>{{^items}}<p>none</p>{{/items}}");
        Value ctx = Value::object();
        Value items = Value::array();
        for (const char* t : {"a", "b"}) {
            Value item = Value::object();
            item.set("title", t);
            items.push(item);
        }
        ctx.set("items", items);
        expectEq("template section", e.render("list.html", ctx), "<ul><li>a</li><li>b</li></ul>");
        Value empty = Value::object();
        expectEq("template inverted", e.render("list.html", empty), "<ul></ul><p>none</p>");
    }
    {
        TemplateEngine e;
        e.add("base.html", "<html><body>{{ content }}</body></html>");
        e.add("post.html", "{{! layout: base.html }}<article>{{ title }}</article>");
        Value ctx = Value::object();
        ctx.set("title", "Hi");
        expectEq("layout chain", e.render("post.html", ctx), "<html><body><article>Hi</article></body></html>");
    }
    {
        TemplateEngine e;
        e.add("partials/head.html", "<title>{{ title }}</title>");
        e.add("page.html", "<head>{{> partials/head.html }}</head>");
        Value ctx = Value::object();
        ctx.set("title", "T");
        expectEq("partial", e.render("page.html", ctx), "<head><title>T</title></head>");
    }
    {
        TemplateEngine e;
        e.add("esc.html", "{{ raw }}|{{{ raw }}}|{{ raw | safe }}");
        Value ctx = Value::object();
        ctx.set("raw", "<b>");
        expectEq("escaping", e.render("esc.html", ctx), "&lt;b&gt;|<b>|<b>");
    }
    {
        TemplateEngine e;
        e.add("d.html", "{{ page.date | date:%Y/%m/%d }} {{ site.title }}");
        Value page = Value::object();
        page.set("date", "2026-03-09");
        Value site = Value::object();
        site.set("title", "Site");
        Value ctx = Value::object();
        ctx.set("page", page);
        ctx.set("site", site);
        expectEq("filter date + dotted", e.render("d.html", ctx), "2026/03/09 Site");
    }
    {
        TemplateEngine e;
        e.add("def.html", "{{ missing | default:\"fallback\" }}");
        expectEq("default filter", e.render("def.html", Value::object()), "fallback");
    }

    // ---------------------------------------------------------- config parsing
    {
        std::vector<std::string> errs;
        const Value v = parseDataBlock("title = \"My Site\"\nnav = [1, 2]\n[build]\nminify = true\n", '=', errs);
        expectEq("config title", v.getString("title"), "My Site");
        expectTrue("config array", v.get("nav") && v.get("nav")->isArray() && v.get("nav")->size() == 2);
        expectTrue("config section", v.get("build") && v.get("build")->getBool("minify"));
    }
    {
        std::vector<std::string> errs;
        const Value v = parseDataBlock("title: Hello\ntags:\n  - cpp\n  - web\ndraft: false\n", ':', errs);
        expectEq("fm title", v.getString("title"), "Hello");
        expectTrue("fm tags", v.get("tags") && v.get("tags")->size() == 2);
        expectTrue("fm bool", v.has("draft") && !v.getBool("draft"));
    }
    {
        const FrontMatter fm = splitFrontMatter("---\ntitle: T\n---\nBody text\n");
        expectTrue("fm present", fm.present);
        expectEq("fm data", fm.data.getString("title"), "T");
        expectEq("fm body", trim(fm.body), "Body text");
    }

    if (failures == 0) {
        std::cout << "All markdown/core tests passed.\n";
        return 0;
    }
    std::cout << failures << " test(s) failed.\n";
    return 1;
}
