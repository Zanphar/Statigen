---
title: The Markdown Kitchen Sink
date: 2026-02-03
description: Tables, footnotes, task lists and every other corner of the parser.
tags: [markdown, guide]
---

This post exists to exercise the renderer. If something here looks broken, it
probably is.[^1]

## Tables

| Feature | Supported | Notes |
|---|:---:|---|
| Tables | yes | Column alignment via `:` |
| Footnotes | yes | Numbered, with backlinks |
| Task lists | yes | `- [x]` syntax |
| Strikethrough | yes | `~~like this~~` |

## Lists that nest

- Build the site
  - with drafts: `--drafts`
  - with minification: `--minify`
- Deploy it
  1. copy `build/`
  2. point a CDN at it

## Tasks

- [x] Write the parser
- [x] Write the templates
- [ ] Write more tests
- [ ] Ship something

## Code, inline and otherwise

Use `statigen serve --port 4000` to develop locally, or inline Python for quick
calculations:

```python
def word_count(text):
    return len(text.split())

print(word_count("a few words"))
```

And for configuration files:

```toml
[build]
paginate = 10
pretty_urls = true
```

## Quotes and asides

> The best build step is the one you can explain in a sentence.
>
> — Someone, probably

A horizontal rule follows.

---

Escapes work too: \*not emphasis\*, \`not code\`, and literal angle brackets
like 3 < 4. So do <abbr title="HyperText Markup Language">inline HTML</abbr>
snippets.

Strikethrough uses double tildes: ~~yesterday's plan~~ today's plan. Em and
strong nest: **bold with *italic* inside**.

[^1]: This footnote is defined at the bottom of the document, like this.
