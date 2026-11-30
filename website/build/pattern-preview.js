// Lets the pattern cards on the home page preview a backdrop on the current
// page. The choice lives in sessionStorage like the palette preview, so it
// survives navigation and disappears when the tab closes.
(() => {
  'use strict';

  const KEY = 'statigen-pattern';
  const PATTERNS = ['none', 'grid', 'paper', 'composition', 'dots', 'diagonal', 'crosshatch', 'waves'];
  const root = document.documentElement;
  const cards = Array.from(document.querySelectorAll('.pattern-card[data-pattern]'));
  const valid = new Set(PATTERNS);

  function stored() {
    try {
      return window.sessionStorage.getItem(KEY) || '';
    } catch (error) {
      return '';
    }
  }

  function remember(pattern) {
    try {
      if (pattern) window.sessionStorage.setItem(KEY, pattern);
      else window.sessionStorage.removeItem(KEY);
    } catch (error) {
      /* private mode: the preview still works for this page */
    }
  }

  function mark() {
    const current = root.dataset.pattern || 'none';
    for (const card of cards) {
      const active = card.dataset.pattern === current;
      card.classList.toggle('is-preview', active);
      card.setAttribute('aria-pressed', active ? 'true' : 'false');
    }
    for (const id of ['build-pattern-command', 'toml-pattern-command']) {
      const command = document.getElementById(id);
      if (command) command.textContent = current;
    }
  }

  function apply(pattern, keep) {
    if (!valid.has(pattern)) return;
    root.dataset.pattern = pattern;
    if (keep) remember(pattern);
    mark();
  }

  const saved = stored();
  if (saved && valid.has(saved)) apply(saved, false);
  else mark();

  // Pages without the cards still restore a backdrop chosen on the home page.
  if (!cards.length) return;

  for (const card of cards) {
    card.addEventListener('click', () => apply(card.dataset.pattern, true));
  }

  const reset = document.getElementById('pattern-reset');
  if (reset) {
    reset.addEventListener('click', () => {
      root.dataset.pattern = 'none';
      remember('');
      mark();
    });
  }
})();
