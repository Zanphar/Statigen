#include "scaffold.hpp"

#include <string>
#include <vector>

#include "common.hpp"

namespace sg {
namespace {

std::string todayDate() { return nowISO().substr(0, 10); }

const char* kStylesheet = R"CSS(:root {
  --bg: #ffffff;
  --fg: #16181d;
  --muted: #5d6472;
  --accent: #2563eb;
  --line: #e6e8ec;
  --surface: #f6f7f9;
  --radius: 10px;
}
@media (prefers-color-scheme: dark) {
  :root {
    --bg: #0f1115;
    --fg: #e8eaf0;
    --muted: #9aa2b1;
    --accent: #7aa2ff;
    --line: #232733;
    --surface: #171a21;
  }
}
* { box-sizing: border-box; }
html { color-scheme: light dark; scroll-behavior: smooth; }
body {
  margin: 0;
  background: var(--bg);
  color: var(--fg);
  font: 17px/1.65 ui-sans-serif, system-ui, -apple-system, "Segoe UI", Roboto, Helvetica, Arial, sans-serif;
  -webkit-font-smoothing: antialiased;
}
.container { max-width: 44rem; margin: 0 auto; padding: 0 1.25rem; }
.site-header {
  display: flex; align-items: center; justify-content: space-between; gap: 1rem;
  max-width: 44rem; margin: 0 auto; padding: 1.1rem 1.25rem;
  border-bottom: 1px solid var(--line);
}
.brand { font-weight: 700; font-size: 1.05rem; color: var(--fg); text-decoration: none; letter-spacing: -0.01em; }
.site-header nav { display: flex; gap: 1.1rem; font-size: 0.95rem; }
.site-header nav a { color: var(--muted); text-decoration: none; }
.site-header nav a:hover { color: var(--accent); }
main { padding: 2.75rem 0 4rem; }
h1, h2, h3 { line-height: 1.25; letter-spacing: -0.02em; }
h1 { font-size: 2.05rem; margin-top: 0; }
h2 { margin-top: 2.2rem; }
a { color: var(--accent); }
.lead { color: var(--muted); font-size: 1.12rem; }
.hero h1 { font-size: 2.6rem; margin-bottom: 0.4rem; }
.prose img { max-width: 100%; height: auto; border-radius: var(--radius); }
.post-list { list-style: none; padding: 0; display: grid; gap: 1.3rem; margin: 1.5rem 0 0; }
.post-list li { border-bottom: 1px solid var(--line); padding-bottom: 1.15rem; }
.post-list li:last-child { border-bottom: 0; }
.post-list a { font-size: 1.15rem; font-weight: 600; text-decoration: none; }
.post-list a:hover { text-decoration: underline; }
.post-list time, .meta { color: var(--muted); font-size: 0.9rem; }
.post-list p { margin: 0.35rem 0 0; color: var(--muted); }
.meta { display: flex; gap: 0.6rem; flex-wrap: wrap; align-items: center; margin: 0 0 1.5rem; }
.post-nav {
  display: flex; justify-content: space-between; gap: 1rem;
  border-top: 1px solid var(--line); margin-top: 3rem; padding-top: 1.25rem; font-size: 0.95rem;
}
pre {
  background: var(--surface); padding: 1rem 1.15rem; border-radius: var(--radius);
  overflow-x: auto; border: 1px solid var(--line); line-height: 1.55;
}
code { font-family: ui-monospace, SFMono-Regular, "Cascadia Code", Consolas, monospace; font-size: 0.92em; }
:not(pre) > code { background: var(--surface); padding: 0.15em 0.4em; border-radius: 5px; border: 1px solid var(--line); }
blockquote { margin: 1.5rem 0; padding: 0.2rem 1.1rem; border-left: 3px solid var(--accent); color: var(--muted); }
table { width: 100%; border-collapse: collapse; font-size: 0.95rem; }
th, td { text-align: left; padding: 0.5rem 0.7rem; border-bottom: 1px solid var(--line); }
th { background: var(--surface); }
.table-wrap { overflow-x: auto; margin: 1.5rem 0; }
hr { border: 0; border-top: 1px solid var(--line); margin: 2.5rem 0; }
.toc {
  background: var(--surface); border: 1px solid var(--line); border-radius: var(--radius);
  padding: 1rem 1.25rem; margin: 1.75rem 0; font-size: 0.94rem;
}
.toc ol { margin: 0; padding-left: 1.1rem; }
.toc-l3 { margin-left: 1rem; }
.toc-l4 { margin-left: 2rem; }
.footnotes { font-size: 0.92rem; color: var(--muted); }
.task-list { list-style: none; padding-left: 0; }
.site-footer { border-top: 1px solid var(--line); padding: 1.5rem 1.25rem; color: var(--muted); font-size: 0.9rem; text-align: center; }
.tag-list { display: flex; flex-wrap: wrap; gap: 0.5rem; list-style: none; padding: 0; }
.tag-list a { background: var(--surface); border: 1px solid var(--line); border-radius: 999px; padding: 0.2rem 0.7rem; font-size: 0.88rem; text-decoration: none; color: var(--muted); }
.tag-list a:hover { color: var(--accent); border-color: var(--accent); }
/* Syntax highlighting */
.c { color: #6b7280; font-style: italic; }
.k { color: #a855f7; }
.s { color: #15803d; }
.m { color: #c2410c; }
.t { color: #0e7490; }
.f { color: #2563eb; }
.a { color: #b45309; }
.g { color: #dc2626; }
.v { color: #a21caf; }
@media (prefers-color-scheme: dark) {
  .c { color: #7c8496; }
  .k { color: #c99bff; }
  .s { color: #86d99b; }
  .m { color: #ffb077; }
  .t { color: #7fd8ea; }
  .f { color: #8fb6ff; }
  .a { color: #f0c07a; }
  .g { color: #ff9b9b; }
  .v { color: #e8a4ff; }
}
)CSS";

const char* kHead = R"HTML(<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>{{#page.title}}{{ page.title }} &middot; {{/page.title}}{{ site.title }}</title>
  {{#page.description}}<meta name="description" content="{{ page.description }}">{{/page.description}}
  <link rel="stylesheet" href="/style.css">
  <link rel="icon" href="/favicon.svg" type="image/svg+xml">
  <link rel="alternate" type="application/atom+xml" title="{{ site.title }}" href="/feed.xml">
</head>)HTML";

const char* kBase = R"HTML(<!doctype html>
<html lang="{{ site.language }}">
{{> partials/head.html }}
<body>
  <header class="site-header">
    <a class="brand" href="/">{{ site.title }}</a>
    <nav>
      {{#site.menu}}<a href="{{ url }}">{{ label }}</a>{{/site.menu}}
    </nav>
  </header>
  <main class="container">
    {{ content }}
  </main>
  {{> partials/footer.html }}
</body>
</html>)HTML";

const char* kFooter = R"HTML(<footer class="site-footer">
  <p>{{{ site.copyright }}}</p>
</footer>)HTML";

const char* kHome = R"HTML({{! layout: base.html }}
<section class="hero">
  <h1>{{ page.title }}</h1>
  {{{ page.content }}}
</section>
<section>
  <h2>Latest posts</h2>
  <ul class="post-list">
  {{#posts}}
    <li>
      <a href="{{ url }}">{{ title }}</a>
      {{#date_display}}<div class="meta"><time datetime="{{ date }}">{{ date_display }}</time></div>{{/date_display}}
      {{#excerpt}}<p>{{ excerpt }}</p>{{/excerpt}}
    </li>
  {{/posts}}
  </ul>
  {{^posts}}<p class="lead">No posts yet — add a Markdown file under <code>content/posts/</code>.</p>{{/posts}}
</section>)HTML";

const char* kPost = R"HTML({{! layout: base.html }}
<article class="post">
  <header class="post-header">
    <h1>{{ page.title }}</h1>
    <div class="meta">
      {{#page.date_display}}<time datetime="{{ page.date }}">{{ page.date_display }}</time>{{/page.date_display}}
      {{#page.reading_time}}<span>&middot; {{ page.reading_time }} min read</span>{{/page.reading_time}}
      {{#page.tags}}<span>&middot;</span>{{#page.tags}}<a href="{{ url }}">{{ name }}</a>{{/page.tags}}{{/page.tags}}
    </div>
  </header>
  {{{ page.content }}}
  <nav class="post-nav">
    <span>{{#page.prev}}<a href="{{ url }}">&larr; {{ title }}</a>{{/page.prev}}</span>
    <span>{{#page.next}}<a href="{{ url }}">{{ title }} &rarr;</a>{{/page.next}}</span>
  </nav>
</article>)HTML";

const char* kPage = R"HTML({{! layout: base.html }}
<article class="page">
  <h1>{{ page.title }}</h1>
  {{#page.description}}<p class="lead">{{ page.description }}</p>{{/page.description}}
  {{{ page.content }}}
</article>)HTML";

const char* kList = R"HTML({{! layout: base.html }}
<h1>{{ page.title }}</h1>
{{#page.description}}<p class="lead">{{ page.description }}</p>{{/page.description}}
<ul class="post-list">
{{#pages}}
  <li>
    <a href="{{ url }}">{{ title }}</a>
    {{#date_display}}<div class="meta"><time datetime="{{ date }}">{{ date_display }}</time></div>{{/date_display}}
    {{#excerpt}}<p>{{ excerpt }}</p>{{/excerpt}}
  </li>
{{/pages}}
</ul>
{{^pages}}<p class="lead">Nothing here yet.</p>{{/pages}}
{{#paginator}}
<nav class="post-nav">
  <span>{{#prev_url}}<a href="{{ prev_url }}">&larr; Newer</a>{{/prev_url}}</span>
  <span>{{ page_number }} / {{ total_pages }}</span>
  <span>{{#next_url}}<a href="{{ next_url }}">Older &rarr;</a>{{/next_url}}</span>
</nav>
{{/paginator}})HTML";

const char* kTags = R"HTML({{! layout: base.html }}
<h1>Tags</h1>
<ul class="tag-list">
{{#tags}}<li><a href="{{ url }}">{{ name }} <span class="meta">({{ count }})</span></a></li>{{/tags}}
</ul>)HTML";

const char* kConfig = R"TOML(# Statigen site configuration
title = "My Statigen Site"
description = "A fast site built with C++."
base_url = "http://localhost:4000"
author = "Your Name"
language = "en"
date_format = "MMMM D, YYYY"
# Site theme: the style sets palette and typography, the pattern the backdrop.
# Run `statigen --list-styles` for every name.
style = "default"
pattern = "none"
# The complete footer line. HTML is allowed; set it to "" to hide it.
copyright = "Copyright &copy; %YEAR% My Statigen Site. All rights reserved."

[build]
content_dir = "content"
output_dir = "build"
templates_dir = "templates"
static_dir = "static"
pretty_urls = true
minify = false
paginate = 0
)TOML";

const char* kIndexMd = R"MD(---
title: Build something fast
description: A tiny static site generator with no runtime dependencies.
layout: home.html
menu: true
menu_order: 1
---

This site is rendered by **Statigen**, a single self-contained executable.
Write Markdown, add a little front matter, and run `statigen` — no Node, no
Ruby, no plugins to install.

- Markdown with tables, footnotes, task lists and syntax highlighting
- Templates with layouts, partials and filters
- Automatic tag pages, Atom feed, sitemap and a live-reload dev server

Edit `content/index.md` to change this text, or start writing in `content/posts/`.
)MD";

const char* kAboutMd = R"MD(---
title: About
description: Who writes here.
layout: page.html
menu: true
menu_order: 2
---

Hello! This is the about page. It is ordinary Markdown with a bit of front
matter at the top.

> Delete this page, or replace it with something about you.

You can reach me at [hello@example.com](mailto:hello@example.com).
)MD";

const char* kFirstPost = R"MD(---
title: Hello, Statigen
date: %DATE%
description: The first post on a brand new site.
tags: [statigen, cpp]
---

Welcome to your new site! This post lives in `content/posts/` and is rendered
with the `post.html` template.

## Why static?

Static sites are fast because the browser gets finished HTML. With a generator
this quick, a full rebuild takes milliseconds:

```cpp
#include <iostream>

int main() {
    std::cout << "hello from C++\n";
}
```

## What next?

1. Change the site title in `statigen.toml`
2. Add a post in `content/posts/`
3. Run `statigen serve` and watch the page reload as you type
)MD";

const char* kFavicon = R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64">
  <rect width="64" height="64" rx="14" fill="#2563eb"/>
  <path d="M20 44V20h13a8 8 0 0 1 0 16H28v8zm8-14h5a2 2 0 0 0 0-4h-5z" fill="#ffffff"/>
  <circle cx="44" cy="40" r="3" fill="#ffffff"/>
</svg>)SVG";

}  // namespace

bool writeScaffold(const std::string& targetDir, std::string& error, std::vector<std::string>* createdFiles) {
    const fs::path root = toPath(targetDir);
    if (isDirectory(root)) {
        const auto existing = listFilesRecursive(root);
        if (!existing.empty()) {
            error = "directory is not empty: " + targetDir;
            return false;
        }
    }
    return writeMissingScaffold(targetDir, error, createdFiles);
}

bool writeMissingScaffold(const std::string& targetDir, std::string& error,
                          std::vector<std::string>* createdFiles) {
    const fs::path root = toPath(targetDir);
    ensureDir(root);

    const std::string date = todayDate();
    const std::string firstPost = replaceAll(kFirstPost, "%DATE%", date);
    const std::string configText = replaceAll(kConfig, "%YEAR%", date.substr(0, 4));

    struct File {
        std::string path;
        std::string content;
    };
    const std::vector<File> files = {
        {"statigen.toml", configText},
        {"content/index.md", kIndexMd},
        {"content/about.md", kAboutMd},
        {"content/posts/" + date + "-hello-statigen.md", firstPost},
        {"templates/base.html", kBase},
        {"templates/home.html", kHome},
        {"templates/post.html", kPost},
        {"templates/page.html", kPage},
        {"templates/list.html", kList},
        {"templates/tags.html", kTags},
        {"templates/partials/head.html", kHead},
        {"templates/partials/footer.html", kFooter},
        {"static/style.css", kStylesheet},
        {"static/favicon.svg", kFavicon},
    };

    for (const auto& file : files) {
        const fs::path path = root / toPath(file.path);
        if (isRegularFile(path)) continue;
        if (!writeFile(path, file.content)) {
            error = "could not write " + toUtf8(path);
            return false;
        }
        if (createdFiles) createdFiles->push_back(file.path);
    }
    return true;
}

}  // namespace sg
