---
title: Themes
description: The twelve styles, eight patterns, the CSS custom properties they expose, and the paper controls.
layout: docs.html
prev_url: /docs/templates/
prev_label: Templates
---

A theme is a style plus a pattern. The style sets the palette, typography,
corner radius and content width; the pattern adds a backdrop texture. Both are
ordinary keys, so a site can record its choice once and forget about it:

```toml
style = "corporate"
pattern = "paper"
paper_margin = "accent"
paper_grid = 24
```

Every build compiles the pair into `<output>/theme.css` and links it from each
page after the site's own stylesheet. The generated sheet sets the page
background, text colour and family, link colour, content width and code-block
radius; everything else in your CSS is left alone. An existing site therefore
picks up a new theme without a single template change.

## Styles

`default`, `corporate`, `business`, `enterprise`, `professional`, `personal`,
`hobby`, `intimate`, `romance`, `love`, `spiritual`, `religious`.

Each style defines a light palette and a dark one; the dark set is applied
through `prefers-color-scheme`, so readers pick it up without a toggle.

## Patterns

`none`, `grid`, `paper`, `composition`, `dots`, `diagonal`, `crosshatch`, `waves`.

`paper` is squared graph paper: a fine grid with a heavier rule on every fifth
line and a margin rule down the left of the text column. It has two controls of
its own:

| Key | Values | Meaning |
| --- | --- | --- |
| `paper_margin` | `accent` (default), `red` | Margin colour: the style's accent or classic red |
| `paper_grid` | `8`–`64`, default `24` | Small-square size in pixels |

At `paper_grid = 16` the squares are fine enough for dense reference pages; at
`40` the page reads like wide squared stock. The heavier rule keeps a five-cell
rhythm at any size.

`composition` is college-ruled notebook paper: evenly spaced rules in the
style's accent and a classic red margin line down the left, independent of the
`paper_margin` and `paper_grid` controls.

## Custom properties

`theme.css` defines variables your own CSS and templates can use:

| Property | Used for |
| --- | --- |
| `--bg`, `--fg`, `--muted` | Page background, body text, secondary text |
| `--accent` | Links, buttons, highlights |
| `--line`, `--surface` | Borders and rules, raised surfaces |
| `--radius` | Corners of cards, code blocks and tags |
| `--max-width` | Content measure for `.container` and the header |
| `--font-body`, `--font-heading` | Font stacks |

Because these are plain custom properties, a site stylesheet can build on them:

```css
.card {
  background: var(--surface);
  border: 1px solid var(--line);
  border-radius: var(--radius);
}
```

## Choosing per build

`--style` and `--pattern` override the configuration for one build, and
`--paper-margin` does the same for the paper margin:

```sh
statigen build --style romance --pattern paper
statigen build --pattern paper --paper-margin red
statigen --list-styles
```

`statigen init my-site --style corporate --pattern paper` records the choice in
the new site's configuration. In Studio the same styles and patterns are in the
header dropdowns, with each style's light and dark swatches and each pattern's
texture previewed over the current style; the margin switch beside the pattern
picker chooses the paper rule's accent or classic red, and the paper-grid slider
in the Build card sets the square size used by the next build or serve.

## In templates

Templates can read the choice, which is useful for switching assets or adding a
class:

```html
<html data-style="{{ site.style }}" data-pattern="{{ site.pattern }}">
<p>Built with the {{ site.style_label }} style.</p>
```

Unknown names do not break a build: an unknown style falls back to `default`,
an unknown pattern to `none`, and an unknown paper margin to `accent`, each with
a warning that names the value it replaced.

<aside class="docs-index-card">
  <p class="eyebrow">Documentation</p>
  <h2><a href="/docs/">Back to the docs overview</a></h2>
  <p>Configuration, templates and themes, in reading order.</p>
</aside>
