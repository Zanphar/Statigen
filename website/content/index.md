---
title: Static sites, one executable
description: Statigen is a static site generator in a single native executable. Markdown, templates, themes, feeds and a live server with no runtime dependencies.
layout: home.html
---

Statigen compiles a folder of Markdown into a finished website. There is no
runtime to install and no plugin tree to maintain: one native executable reads
your content, renders your templates, highlights your code and writes plain HTML,
CSS and XML.

It is written in C++20 and links nothing beyond the platform's own libraries, so
the same small binary builds a five-page brochure or a blog with tags,
pagination, a table of contents and an Atom feed.

Every build is a single process reading files and writing files. A full rebuild of
a small site finishes in milliseconds, and files are only rewritten when their
bytes change — which keeps deploys, file watchers and caches quiet.

Statigen Studio, the optional Windows front end, links the same engine directly,
so what you see in its console is exactly what the command line would print.
