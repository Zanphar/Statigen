// Highlights the docs sidebar entry for the page being read. The links are
// plain anchors in the template, so the current page is matched here against
// location.pathname, including a deployments base path.
(() => {
  'use strict';

  const navs = document.querySelectorAll('.docs-nav nav');
  if (!navs.length) return;
  const currentLabel = document.querySelector('.docs-nav-dropdown-current');

  function normalize(path) {
    let value = path.replace(/index\.html$/, '');
    if (!value.endsWith('/')) value += '/';
    return value;
  }

  const here = normalize(window.location.pathname);
  for (const nav of navs) {
    for (const link of nav.querySelectorAll('a[href]')) {
      const target = new URL(link.getAttribute('href'), window.location.origin);
      if (normalize(target.pathname) !== here) continue;
      link.classList.add('is-current');
      link.setAttribute('aria-current', 'page');
      if (currentLabel) currentLabel.textContent = link.textContent.trim();
    }
  }
})();
