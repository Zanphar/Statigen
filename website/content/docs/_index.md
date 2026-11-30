---
title: Documentation
description: How to configure a site, write templates and pick a theme — everything between scaffolding and publishing.
next_url: /docs/configuration/
next_label: Configuration
---

Three pages cover the parts of Statigen you touch after `statigen init`:
the configuration file, the template language, and the theme system. Each one
matches the behaviour of the current release rather than a roadmap.

## The documents that ship

`README.md`, `CHANGES.md` and `LICENSE.md` in the project root are the only
copies edited by hand. Every build — `build.sh`, `build.bat` or CMake — copies
them into `bin/` beside the executables, so the shipped README, changelog and
licence always match the build they arrived with. Editing a `bin/` copy
directly is pointless: the next build overwrites it, and CI compares the two
and fails if they differ.
