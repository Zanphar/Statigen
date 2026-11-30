---
title: Configuration
description: Every key in statigen.toml, what it changes, and which table it lives in.
layout: docs.html
prev_url: /docs/
prev_label: Overview
next_url: /docs/templates/
next_label: Templates
---

Statigen reads `statigen.toml` from the site root. Top-level keys describe the
site; `[build]` keys change how output is written. A `[site]` table is also
accepted for the metadata keys, so either style works.

```toml
title = "Statigen Journal"
description = "Notes on fast static sites."
base_url = "https://example.com"
author = "Buffy"
language = "en"
date_format = "MMMM D, YYYY"
style = "corporate"
pattern = "paper"
paper_grid = 24
copyright = "Copyright &copy; 2026 Statigen Journal."

[build]
output_dir = "build"
pretty_urls = true
paginate = 10
minify = false
```

## Site keys

| Key | Default | What it does |
| --- | --- | --- |
| `title` | `My Statigen Site` | Site name, used in templates and the feed |
| `description` | — | Feed subtitle and default meta description |
| `base_url` | — | Absolute URL for feeds, sitemap and permalinks |
| `author` | — | Feed author and `site.author` |
| `language` | `en` | `lang` attribute and feed language |
| `date_format` | `MMMM D, YYYY` | Format for `date_display` |
| `copyright` | generated | Complete footer line, inserted as HTML |
| `style`, `pattern` | `default`, `none` | Theme pair, see [Themes](/docs/themes/) |
| `paper_margin` | `accent` | Paper margin: `accent` or `red` |
| `paper_grid` | `24` | Paper square size in pixels, 8–64 |

`copyright` is raw HTML, so entities and links work. Set it to an empty string
to hide the footer line; leave it out and `site.copyright` becomes
`Copyright © <year> <title>. All rights reserved.`

## Build keys

These live under `[build]`, though most are also accepted at the top level.

| Key | Default | What it does |
| --- | --- | --- |
| `content_dir` | `content` | Folder of Markdown and HTML pages |
| `templates_dir` | `templates` | Folder of templates, layouts and partials |
| `static_dir` | `static` | Copied verbatim into the output |
| `output_dir` | `build` | Where the finished site is written |
| `posts_section` | `posts` | Section treated as the blog index |
| `list_template` | `list.html` | Template for section and tag listings |
| `pretty_urls` | `true` | `/about/` instead of `/about.html` |
| `paginate` | `0` | Items per listing page; `0` disables paging |
| `feed_count` | `20` | Entries in the Atom feed |
| `words_per_minute` | `200` | Basis for reading times |
| `minify` | `false` | Collapse generated HTML onto one line |
| `highlight` | `true` | Syntax highlighting in fenced code |
| `smart_typography` | `true` | Curly quotes, dashes and ellipses |
| `emoji` | `true` | Emoji shortcodes and ASCII emoticons in prose |
| `tables`, `footnotes` | `true` | Markdown extensions |
| `sitemap`, `feed`, `robots` | `true` | Generated support files |
| `tag_pages` | `true` | A page per tag |
| `clean_output` | `true` | Remove stale files before writing |
| `palettes_js` | `auto` | Write `palettes.js` with every style's custom properties; generated automatically when the home template references it, and `true` forces it |

## Precedence

Command line flags win over the file: `--output` overrides `output_dir`,
`--minify` turns minification on, `--drafts` publishes drafts, and `--style`,
`--pattern` and `--paper-margin` override the theme for one build.

Keys Statigen does not recognise are not errors. They stay available to
templates as `{{ site.your_key }}`, which makes site-specific values easy to
keep beside the rest of the configuration.

## Front matter

Per-page settings belong in the page's own front matter, not here:

```markdown
---
title: Hello, Statigen
date: 2026-01-12
tags: [statigen, cpp]
description: A generator that fits in one binary.
draft: false
layout: post.html
---
```

`title`, `date`, `tags`, `description`, `draft`, `layout`, `slug` and
`permalink` are read directly; every other key is passed through to the
template.

<aside class="docs-index-card">
  <p class="eyebrow">Documentation</p>
  <h2><a href="/docs/">Back to the docs overview</a></h2>
  <p>Configuration, templates and themes, in reading order.</p>
</aside>
