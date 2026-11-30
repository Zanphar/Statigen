---
title: Templates, Layouts and Filters
date: 2026-03-20
updated: 2026-03-24
description: How the template engine binds data, and how to shape it.
tags: [templates, cpp]
---

Templates are Mustache-flavoured: variables, sections, inverted sections and
partials. There is no evaluation, no arbitrary code, and no way to accidentally
run a query in a loop.

## Layouts

A template declares its parent on the first line:

```html
{{! layout: base.html }}
<article>
  <h1>{{ page.title }}</h1>
  {{{ page.content }}}
</article>
```

The layout receives the rendered output as `content`. Chains work: a page can
extend a section layout, which extends the site shell.

## Context

Every page is rendered with these bindings:

| Binding | Contents |
|---|---|
| `site` | Title, description, author, menu, tags |
| `page` | Front matter plus `content`, `toc`, `prev`, `next` |
| `pages` | All regular pages, newest first |
| `posts` | Pages in the configured posts section |
| `section` | Current section: title, url, pages, count |
| `paginator` | Page numbers and neighbouring URLs |

## Filters

Values can be piped through filters:

```html
{{ page.date | date:%Y-%m-%d }}
{{ page.title | upper }}
{{ page.excerpt | truncate:120 }}
{{ page.tags | join:", " }}
```

Escaping is on by default. `{{ ... }}` escapes, `{{{ ... }}}` does not — use the
triple form for anything already rendered to HTML.

## Escaping, demonstrated

The previous paragraph contains this literal text: `{{ page.title }}`. It
rendered correctly because it was inside a code span.
