// Searches the documentation by heading and body text. The rendered pages are
// the index: each is fetched once on the first keystroke, its h2/h3 headings are
// collected with their anchors, and paragraphs, list items, table rows and
// code blocks are kept as searchable passages. The same index powers the
// sidebar search and the header launcher.
(() => {
  'use strict';

  // Pages live at <base>/docs/…, wherever the site is mounted. On a guide page
  // the prefix is everything before /docs/; elsewhere it is the current
  // directory, so the header search works from the home page too.
  const marker = '/docs/';
  const at = window.location.pathname.indexOf(marker);
  const root =
    at === -1
      ? window.location.pathname.replace(/[^/]*$/, '')
      : window.location.pathname.slice(0, at + 1);
  const base = root + 'docs/';
  const pages = ['configuration/', 'templates/', 'themes/'];

  let entries = null;
  let pending = null;

  function collect(doc, page) {
    const title = doc.querySelector('.docs-body h1');
    const pageName = title ? title.textContent.trim() : page.replace('/', '');
    const body = doc.querySelector('.docs-body');
    if (!body) return [];

    const found = [];
    const seen = new Set();
    let section = { heading: pageName, id: '' };

    for (const node of body.querySelectorAll('h2[id], h3[id], p, li, tr, pre')) {
      if (node.matches('h2[id], h3[id]')) {
        section = { heading: node.textContent.trim(), id: node.id };
        found.push({
          page: pageName,
          heading: section.heading,
          url: base + page + '#' + section.id,
          kind: 'heading'
        });
        continue;
      }

      if (node.closest('nav, .toc, .docs-pager, .docs-index-card')) continue;

      const isCode = node.matches('pre');
      const text = node.textContent.replace(/\s+/g, ' ').trim();
      if (!text || seen.has(text) || (!isCode && text.length < 24)) continue;
      seen.add(text);
      found.push({
        page: pageName,
        heading: section.heading,
        url: base + page + (section.id ? '#' + section.id : ''),
        excerpt: text,
        kind: isCode ? 'code' : 'body'
      });
    }
    return found;
  }

  async function build() {
    const groups = await Promise.all(
      pages.map(async (page) => {
        try {
          const response = await fetch(base + page, { credentials: 'same-origin' });
          if (!response.ok) return [];
          const doc = new DOMParser().parseFromString(await response.text(), 'text/html');
          return collect(doc, page);
        } catch (error) {
          return [];
        }
      })
    );
    entries = groups.flat();
    return entries;
  }

  function load() {
    if (entries) return Promise.resolve(entries);
    if (!pending) {
      pending = build().finally(() => {
        pending = null;
      });
    }
    return pending;
  }

  function clear(results, empty) {
    results.textContent = '';
    results.hidden = true;
    empty.hidden = true;
  }

  function excerptAround(text, query) {
    const at = text.toLowerCase().indexOf(query.toLowerCase());
    if (at === -1) return text.slice(0, 120);

    const radius = 48;
    let start = Math.max(0, at - radius);
    let end = Math.min(text.length, at + query.length + radius);

    if (start > 0) {
      const space = text.indexOf(' ', start);
      if (space !== -1 && space < at) start = space + 1;
    }
    if (end < text.length) {
      const space = text.lastIndexOf(' ', end);
      if (space !== -1 && space > at + query.length) end = space;
    }
    return (start > 0 ? '… ' : '') + text.slice(start, end).trim() + (end < text.length ? ' …' : '');
  }

  function appendHighlighted(target, text, query) {
    const lower = text.toLowerCase();
    const needle = query.toLowerCase();
    let start = 0;
    let at = lower.indexOf(needle);
    while (at !== -1) {
      target.append(document.createTextNode(text.slice(start, at)));
      const mark = document.createElement('mark');
      mark.textContent = text.slice(at, at + needle.length);
      target.append(mark);
      start = at + needle.length;
      at = lower.indexOf(needle, start);
    }
    target.append(document.createTextNode(text.slice(start)));
  }

  function render(results, empty, matches, query) {
    results.textContent = '';
    if (!matches.length) {
      results.hidden = true;
      empty.textContent = 'No heading, text or code matches that.';
      empty.hidden = false;
      return;
    }
    empty.hidden = true;
    for (const entry of matches) {
      const item = document.createElement('li');
      const link = document.createElement('a');
      link.href = entry.url;

      const page = document.createElement('span');
      page.className = 'docs-search-page';
      page.textContent = entry.page;

      const heading = document.createElement('span');
      heading.className = 'docs-search-heading';
      heading.textContent = entry.heading;

      link.append(page, heading);

      if (entry.excerpt) {
        const excerpt = document.createElement('span');
        excerpt.className = entry.kind === 'code'
          ? 'docs-search-excerpt docs-search-code'
          : 'docs-search-excerpt';
        appendHighlighted(excerpt, excerptAround(entry.excerpt, query), query);
        link.append(excerpt);
      }

      item.append(link);
      results.append(item);
    }
    results.hidden = false;
  }

  function mount(input, results, empty) {
    if (!input || !results || !empty || input.dataset.docsSearchBound === '1') return;
    input.dataset.docsSearchBound = '1';

    input.addEventListener('input', async () => {
      const query = input.value.trim().toLowerCase();
      if (query.length < 2) {
        clear(results, empty);
        return;
      }
      const all = await load();
      if (input.value.trim().toLowerCase() !== query) return;

      const headings = [];
      const bodies = [];
      for (const entry of all) {
        if (entry.kind === 'heading') {
          if ((entry.page + ' ' + entry.heading).toLowerCase().includes(query)) headings.push(entry);
        } else if (entry.excerpt.toLowerCase().includes(query)) {
          bodies.push(entry);
        }
      }
      render(results, empty, [...headings, ...bodies].slice(0, 12), query);
    });

    input.addEventListener('keydown', (event) => {
      if (event.key === 'Escape') {
        input.value = '';
        clear(results, empty);
        input.blur();
        return;
      }
      if (event.key === 'Enter') {
        const first = results.querySelector('a');
        if (first) {
          event.preventDefault();
          first.click();
        }
      }
    });
  }

  window.StatigenDocsSearch = { mount };

  // The sidebar box on guide pages and the docs overview.
  const input = document.getElementById('docs-search-input');
  if (input) {
    mount(
      input,
      document.getElementById('docs-search-results'),
      document.getElementById('docs-search-empty')
    );
  }
})();
