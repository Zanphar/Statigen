// Marks the header link for what is being read, so the navigation shows the
// reader where they are: documentation pages match by path, and the home page
// follows whichever section is in view. The pill itself is styled in style.css.
(() => {
  'use strict';

  const links = Array.from(document.querySelectorAll('.nav a[href]'));
  if (!links.length) return;

  const normalize = (path) => {
    let value = path.replace(/index\.html$/, '');
    if (!value.endsWith('/')) value += '/';
    return value;
  };

  const entries = links.map((link) => {
    const url = new URL(link.getAttribute('href'), window.location.origin);
    return { link, path: normalize(url.pathname), hash: url.hash };
  });

  let current = null;

  const mark = (link, state) => {
    if (link === current) return;
    if (current) {
      current.classList.remove('is-current');
      current.removeAttribute('aria-current');
    }
    current = link;
    if (!current) return;
    current.classList.add('is-current');
    current.setAttribute('aria-current', state);
  };

  const here = normalize(window.location.pathname);

  // A non-anchor link is current for its own page and anything below it, so
  // every documentation guide marks "Docs".
  const page = entries.find((entry) => !entry.hash &&
    (entry.path === here || (entry.path !== '/' && here.startsWith(entry.path))));
  if (page) {
    mark(page.link, 'page');
    return;
  }

  // On the home page the links point at sections, so follow the one in view.
  const sections = entries
    .filter((entry) => entry.hash && entry.path === here)
    .map((entry) => ({ link: entry.link, target: document.getElementById(entry.hash.slice(1)) }))
    .filter((entry) => entry.target);
  if (!sections.length) return;

  const header = document.querySelector('.top');
  let frame = 0;

  const update = () => {
    frame = 0;
    const line = (header ? header.getBoundingClientRect().height : 0) + 16;
    let reached = null;
    for (const section of sections) {
      if (section.target.getBoundingClientRect().top - line <= 0) reached = section;
    }
    mark(reached ? reached.link : null, 'location');
  };

  const schedule = () => {
    if (!frame) frame = window.requestAnimationFrame(update);
  };

  window.addEventListener('scroll', schedule, { passive: true });
  window.addEventListener('resize', schedule);
  update();
})();
