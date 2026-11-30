---
title: Templates
description: The template language, the variables each page receives, and the filters available.
layout: docs.html
prev_url: /docs/configuration/
prev_label: Configuration
next_url: /docs/themes/
next_label: Themes
---

Templates are HTML files in `templates/`. Statigen fills them with page data
using a small Mustache-style language: `{{ value }}` inserts escaped text,
`{{{ value }}}` inserts markup unchanged, `{{#list}}…{{/list}}` repeats a block,
`{{^list}}…{{/list}}` renders when the value is empty, and
`{{> partials/head.html }}` includes another template.

```html
{{! layout: base.html }}

<article class="post">
  <h1>{{ page.title }}</h1>

  {{#page.description}}
  <p class="lead">{{ page.description }}</p>
  {{/page.description}}

  {{#page.tags}}
  <a class="tag" href="{{ url }}">{{ name }}</a>
  {{/page.tags}}

  {{{ page.content }}}
</article>
```

## Layouts

The first line of a template can name a layout:
`{{! layout: base.html }}`. The rendered page is handed to that layout as
`content`, so a layout is an ordinary template with `{{ content }}` where the
page belongs. Layouts can themselves declare a layout, which makes chains such
as `post.html` → `base.html` → `shell.html` work without configuration.

```html
<!-- templates/base.html -->
<!doctype html>
<html lang="{{ site.language }}">
  {{> partials/head.html }}
  <body>
    {{> partials/header.html }}
    <main>{{ content }}</main>
    {{> partials/footer.html }}
  </body>
</html>
```

## Context

| Binding | Contents |
| --- | --- |
| `site` | `title`, `description`, `url`, `base_url`, `author`, `language`, `menu`, `tags`, `sections`, `page_count`, `build_day`, `copyright`, `generator`, `version`, plus extra config keys |
| `page` | All front matter, plus `url`, `permalink`, `slug`, `section`, `date`, `date_display`, `date_iso`, `excerpt`, `summary`, `tags`, `tag_names`, `words`, `reading_time`, `content`, `toc`, `headings`, `prev`, `next` |
| `pages` | Every regular page, newest first |
| `posts` | Pages in the `posts_section` section |
| `section` | `name`, `title`, `url`, `count`, `pages`, `description` |
| `tags` | `name`, `slug`, `url`, `count` for each tag |
| `paginator` | `page_number`, `total_pages`, `total_items`, `per_page`, `prev_url`, `next_url`, `links` |
| `tag` | The current tag on a tag page |

Listing entries (`pages`, `posts`, `section.pages`, `prev`, `next`) are page
summaries: everything in `page` except `content`, `toc` and `headings`.

## Escaping

Values are HTML-escaped by default, which is what you want for titles and
descriptions. Use triple braces only for content you have already rendered or
that you trust:

```html
<h1>{{ page.title }}</h1>   <!-- &lt; is escaped -->
{{{ page.content }}}        <!-- rendered Markdown, inserted raw -->
```

## Filters

A filter follows a pipe and transforms the value; filters chain left to right.

| Filter | Example | Result |
| --- | --- | --- |
| `upper`, `lower` | `{{ title \| upper }}` | `HELLO` |
| `capitalize`, `title` | `{{ "hello world" \| title }}` | `Hello World` |
| `trim`, `strip` | `{{ text \| trim }}` | Whitespace removed |
| `slug` | `{{ "Hello, World" \| slug }}` | `hello-world` |
| `escape`, `safe` | `{{ html \| escape }}` | Escaped or trusted |
| `length`, `words` | `{{ page.content \| words }}` | Word count |
| `first`, `last` | `{{ tags \| first }}` | One item |
| `join:", "` | `{{ tag_names \| join:", " }}` | `cpp, notes` |
| `truncate:160` | `{{ excerpt \| truncate:160 }}` | Trimmed text |
| `date:%Y-%m-%d` | `{{ page.date \| date:%Y-%m-%d }}` | `2026-01-12` |
| `number`, `plus:1` | `{{ index \| plus:1 }}` | Arithmetic |
| `reverse`, `replace:"a,b"` | `{{ list \| reverse }}` | Reordered |
| `default:"…"` | `{{ page.author \| default:"Anonymous" }}` | Fallback |

Filters are case-insensitive and an unknown name leaves the value untouched, so
a typo in a template produces output rather than an error.

## Listing pages

At `/docs/` this site uses `templates/list.html` to show its child pages:

```html
<div class="grid cards">
  {{#pages}}
  <article class="card">
    <h2><a href="{{ url }}">{{ title }}</a></h2>
    {{#excerpt}}<p>{{ excerpt }}</p>{{/excerpt}}
  </article>
  {{/pages}}
</div>
```

The same template renders section pages and tag pages, so `{{#tag}}` tells you
whether the listing is filtered.

<aside class="docs-index-card">
  <p class="eyebrow">Documentation</p>
  <h2><a href="/docs/">Back to the docs overview</a></h2>
  <p>Configuration, templates and themes, in reading order.</p>
</aside>
