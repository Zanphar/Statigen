// The header launcher for the documentation search: a panel below the sticky
// header, using the same index and rendering as the sidebar box on guide pages.
(() => {
  'use strict';

  const toggle = document.getElementById('site-search-toggle');
  const panel = document.getElementById('site-search');
  const input = document.getElementById('site-search-input');
  const results = document.getElementById('site-search-results');
  const empty = document.getElementById('site-search-empty');
  if (!toggle || !panel || !input || !results || !empty) return;

  if (window.StatigenDocsSearch) {
    window.StatigenDocsSearch.mount(input, results, empty);
  }

  function resultLinks() {
    return [...results.querySelectorAll('a[href]')].filter((link) => link.getClientRects().length);
  }

  function focusableItems() {
    return [input, ...resultLinks()].filter((item) => item.getClientRects().length);
  }

  function moveThroughResults(direction) {
    const links = resultLinks();
    if (!links.length) return false;
    const active = document.activeElement;
    const index = links.indexOf(active);
    const next = index === -1
      ? (direction > 0 ? 0 : links.length - 1)
      : (index + direction + links.length) % links.length;
    links[next].focus();
    return true;
  }

  function trapTab(event) {
    const items = focusableItems();
    if (!items.length) return;
    const first = items[0];
    const last = items[items.length - 1];
    const active = document.activeElement;

    if (event.shiftKey) {
      if (active === first || !panel.contains(active)) {
        event.preventDefault();
        last.focus();
      }
    } else if (active === last || !panel.contains(active)) {
      event.preventDefault();
      first.focus();
    }
  }

  function open() {
    panel.hidden = false;
    toggle.setAttribute('aria-expanded', 'true');
    results.scrollTop = 0;
    input.focus();
  }

  function close(restoreFocus) {
    panel.hidden = true;
    toggle.setAttribute('aria-expanded', 'false');
    if (restoreFocus) toggle.focus();
  }

  toggle.addEventListener('click', () => {
    if (panel.hidden) open();
    else close(false);
  });

  document.addEventListener('click', (event) => {
    if (panel.hidden) return;
    if (panel.contains(event.target) || toggle.contains(event.target)) return;
    close(false);
  });

  document.addEventListener('keydown', (event) => {
    if (event.key !== 'Escape' || panel.hidden) return;
    close(true);
  });

  panel.addEventListener('keydown', (event) => {
    if (event.key === 'Tab') {
      trapTab(event);
      return;
    }
    if (event.altKey || event.ctrlKey || event.metaKey) return;
    if (event.key !== 'ArrowDown' && event.key !== 'ArrowUp') return;
    if (document.activeElement !== input && !results.contains(document.activeElement)) return;
    if (moveThroughResults(event.key === 'ArrowDown' ? 1 : -1)) event.preventDefault();
  });
})();
