// Lets the home page preview any style on the whole page: the clicked palette's
// custom properties are applied to <html>, which every rule in theme.css reads.
// The choice lives in sessionStorage and in a shareable ?style= query parameter,
// so it survives reloads and page changes in this tab.
(() => {
  'use strict';

  const KEY = 'statigen-style';
  const palettes = window.STATIGEN_PALETTES || {};
  const root = document.documentElement;
  const darkQuery = window.matchMedia ? window.matchMedia('(prefers-color-scheme: dark)') : null;
  let current = '';

  function stored() {
    try {
      return window.sessionStorage.getItem(KEY) || '';
    } catch (error) {
      return '';
    }
  }

  function linkedStyle() {
    const fromUrl = new URLSearchParams(window.location.search).get('style') || '';
    return palettes[fromUrl] ? fromUrl : '';
  }

  function rememberInUrl(style) {
    try {
      const url = new URL(window.location.href);
      if (style) url.searchParams.set('style', style);
      else url.searchParams.delete('style');
      window.history.replaceState(null, '', url.pathname + url.search + url.hash);
    } catch (error) {
      /* history is unavailable in some embedded views */
    }
  }

  function remember(style) {
    try {
      if (style) window.sessionStorage.setItem(KEY, style);
      else window.sessionStorage.removeItem(KEY);
    } catch (error) {
      /* private mode: the preview still works for this page */
    }
  }

  function paletteFor(style) {
    const entry = palettes[style];
    if (!entry) return null;
    return darkQuery && darkQuery.matches && entry.dark ? entry.dark : entry.light;
  }

  function clearProperties() {
    const names = new Set();
    for (const entry of Object.values(palettes)) {
      for (const name of Object.keys(entry.light)) names.add(name);
      for (const name of Object.keys(entry.dark || {})) names.add(name);
    }
    for (const name of names) root.style.removeProperty(name);
  }

  function mark() {
    for (const item of document.querySelectorAll('.palette li[data-style]')) {
      const active = item.dataset.style === current;
      item.classList.toggle('is-preview', active);
      item.setAttribute('aria-pressed', active ? 'true' : 'false');
    }
    document.documentElement.dataset.previewStyle = current;
    const style = current || root.dataset.style || 'default';
    for (const id of ['build-style-command', 'toml-style-command']) {
      const command = document.getElementById(id);
      if (command) command.textContent = style;
    }
  }

  function apply(style) {
    const palette = paletteFor(style);
    if (!palette) return reset();
    clearProperties();
    for (const [name, value] of Object.entries(palette)) {
      root.style.setProperty(name, value);
    }
    current = style;
    remember(style);
    rememberInUrl(style);
    mark();
  }

  function reset() {
    clearProperties();
    current = '';
    remember('');
    rememberInUrl('');
    mark();
  }

  // Apply a linked or remembered choice as early as possible to avoid a flash
  // of the site's own palette. A shared ?style= link wins over sessionStorage.
  const linked = linkedStyle();
  const saved = linked || stored();
  if (saved && palettes[saved]) {
    if (linked) remember(saved);
    const palette = paletteFor(saved);
    for (const [name, value] of Object.entries(palette)) {
      root.style.setProperty(name, value);
    }
    current = saved;
  } else if (saved) {
    remember('');
  }

  if (darkQuery) {
    const follow = () => {
      if (current) apply(current);
    };
    if (darkQuery.addEventListener) darkQuery.addEventListener('change', follow);
    else if (darkQuery.addListener) darkQuery.addListener(follow);
  }

  document.addEventListener('click', (event) => {
    const item = event.target.closest('.palette li[data-style]');
    if (item) {
      apply(item.dataset.style);
      return;
    }
    if (event.target.closest('#palette-reset')) {
      event.preventDefault();
      reset();
    }
  });

  document.addEventListener('keydown', (event) => {
    if (event.key !== 'Enter' && event.key !== ' ') return;
    const item = event.target.closest('.palette li[data-style]');
    if (!item) return;
    event.preventDefault();
    apply(item.dataset.style);
  });

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', mark);
  } else {
    mark();
  }
})();
