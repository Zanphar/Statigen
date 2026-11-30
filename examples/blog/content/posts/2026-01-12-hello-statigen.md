---
title: Hello, Statigen
date: 2026-01-12
description: A generator that fits in one binary.
tags: [statigen, cpp]
---

Static site generators usually arrive with a package manager attached. This one
arrives as a single executable: no Node, no Ruby, no plugin ecosystem to keep
up to date.

## Why bother?

A blog is a tree of text files. Turning them into HTML is a solved problem, and
it is fast — the whole site builds in a few milliseconds:

```cpp
#include <iostream>
#include <string>

int main() {
    const std::string title = "Statigen";
    std::cout << "building " << title << "\n";
    return 0;
}
```

## The build pipeline

1. Read `content/**` and split the front matter from the body
2. Render Markdown to HTML
3. Bind `page`, `site`, `pages` and friends into a template
4. Write finished files into `build/`

That is the entire trick. Everything else is detail.

<!--more-->

## What you get for free

- Pretty URLs with no trailing surprises
- An Atom feed and a sitemap, generated from the same data
- Tag pages, section listings and pagination
- A dev server that rebuilds and reloads while you type

The rest of this journal digs into the details.
