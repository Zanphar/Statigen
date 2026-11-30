// Checks the documentation navigation where it changes shape: the phone
// dropdown at 320 px, the sidebar link strip at 768 px, and the same strip at
// 860 px, the widest width before the desktop sidebar returns. The dropdown must
// open over the page without overflowing or clipping, keep its spacing, hold
// every row to a 44 px touch target and reach WCAG AA in the colour scheme the
// browser reports; the strip must show instead of the dropdown, keep its rows
// 44 px tall, inside the viewport and clear of each other, whether or not they
// wrap.
// tests/gallery_responsive_test.sh injects this into the built docs pages and
// loads one in a fixed-width frame, once per width and colour scheme.
(() => {
  'use strict';

  const requested = Number(new URLSearchParams(window.location.search).get('docs-dropdown-check'));
  if (!Number.isFinite(requested) || requested <= 0) return;

  const failures = [];
  const fail = (message) => failures.push(message);

  const parseColor = (value) => {
    const match = /rgba?\(([^)]+)\)/.exec(value || '');
    if (!match) return null;
    const parts = match[1].split(/[,\s/]+/).filter(Boolean).map(Number);
    if (parts.length < 3 || parts.some((part) => Number.isNaN(part))) return null;
    return { r: parts[0], g: parts[1], b: parts[2], a: parts.length > 3 ? parts[3] : 1 };
  };

  const over = (top, bottom) => ({
    r: top.r * top.a + bottom.r * (1 - top.a),
    g: top.g * top.a + bottom.g * (1 - top.a),
    b: top.b * top.a + bottom.b * (1 - top.a),
    a: 1,
  });

  // The first painted background behind an element, with any translucent layers
  // above it composited over the one below.
  const backgroundOf = (element) => {
    const layers = [];
    for (let node = element; node; node = node.parentElement) {
      const color = parseColor(getComputedStyle(node).backgroundColor);
      if (!color || color.a === 0) continue;
      layers.push(color);
      if (color.a >= 1) break;
    }
    let background = { r: 255, g: 255, b: 255, a: 1 };
    for (let index = layers.length - 1; index >= 0; index -= 1) {
      background = over(layers[index], background);
    }
    return background;
  };

  const luminance = ({ r, g, b }) => {
    const channel = (value) => {
      const v = value / 255;
      return v <= 0.03928 ? v / 12.92 : ((v + 0.055) / 1.055) ** 2.4;
    };
    return 0.2126 * channel(r) + 0.7152 * channel(g) + 0.0722 * channel(b);
  };

  const contrast = (foreground, background) => {
    const first = luminance(foreground);
    const second = luminance(background);
    return (Math.max(first, second) + 0.05) / (Math.min(first, second) + 0.05);
  };

  const checkContrast = (label, style, background) => {
    if (!style) {
      fail(`${label} is missing`);
      return;
    }
    const color = parseColor(style.color);
    if (!color) {
      fail(`${label} has no readable colour`);
      return;
    }
    const ratio = contrast(color, background);
    if (ratio < 4.5) fail(`${label} contrast is ${ratio.toFixed(2)}:1, below 4.5:1`);
  };

  // These links are tapped, not clicked: anything shorter than 44 px is a
  // miss-prone target.
  const checkTouchTargets = (label, elements) => {
    elements.forEach((element, index) => {
      const height = element.getBoundingClientRect().height;
      if (height < 43.5) {
        fail(`${label} ${index + 1} is ${height.toFixed(1)}px tall, below the 44px touch target`);
      }
    });
  };

  const checkInsideViewport = (label, rect, pageWidth) => {
    if (rect.left < -1 || rect.right > pageWidth + 1) {
      fail(`${label} escapes the viewport horizontally`);
    }
  };

  const checkPhone = (pageWidth) => {
    const dropdown = document.querySelector('.docs-nav-dropdown');
    const summary = dropdown && dropdown.querySelector('summary');
    const menu = dropdown && dropdown.querySelector('nav');
    const search = document.querySelector('.docs-nav .docs-search');
    const note = document.querySelector('.docs-nav-note');

    if (!dropdown) fail('.docs-nav-dropdown is missing');
    if (!summary) fail('the dropdown summary is missing');
    if (!menu) fail('the dropdown menu is missing');
    if (!dropdown || !summary || !menu) return;

    if (getComputedStyle(dropdown).display === 'none') fail(`the dropdown is hidden at ${requested}px`);

    // Chrome keeps a layout box for the collapsed menu inside a hidden
    // `::details-content`, so ask what is actually painted there instead.
    if (dropdown.open) fail('the dropdown starts open');
    const closedRect = menu.getBoundingClientRect();
    const closedHit = closedRect.height > 1
      ? document.elementFromPoint(closedRect.left + 4, closedRect.top + 4)
      : null;
    if (closedHit && menu.contains(closedHit)) fail('the closed menu paints its links');

    dropdown.open = true;
    if (!dropdown.open) fail('the dropdown did not open');

    const summaryRect = summary.getBoundingClientRect();
    const menuRect = menu.getBoundingClientRect();

    if (summaryRect.width < 2 || summaryRect.height < 2) fail('the summary has no rendered area');
    checkInsideViewport('the summary', summaryRect, pageWidth);
    if (menuRect.width < 2 || menuRect.height < 2) fail('the open menu has no rendered area');
    checkInsideViewport('the open menu', menuRect, pageWidth);
    if (menu.scrollWidth > menu.clientWidth + 1) fail('the open menu clips its links');

    const rows = Array.from(menu.querySelectorAll('a[href]'));
    if (rows.length === 0) fail('the open menu has no rows');
    checkTouchTargets('menu row', rows);
    if (summaryRect.height < 43.5) {
      fail(`the summary is ${summaryRect.height.toFixed(1)}px tall, below the 44px touch target`);
    }

    if (summaryRect.top - menuRect.bottom > 0) fail('the open menu sits above its summary');
    if (menuRect.top - summaryRect.bottom < 2) {
      fail(`the menu is ${(menuRect.top - summaryRect.bottom).toFixed(1)}px from its summary`);
    }
    if (search) {
      const gap = summaryRect.top - search.getBoundingClientRect().bottom;
      if (gap < 8) fail(`the summary is ${gap.toFixed(1)}px from the search box`);
    }
    if (note) {
      const noteRect = note.getBoundingClientRect();
      const gap = noteRect.top - Math.max(menuRect.bottom, summaryRect.bottom);
      if (gap < 8) fail(`the note is ${gap.toFixed(1)}px from the dropdown`);
    }

    const label = dropdown.querySelector('.docs-nav-dropdown-label');
    const current = dropdown.querySelector('.docs-nav-dropdown-current');
    const selected = rows.find((link) => link.classList.contains('is-current'));
    const inactive = rows.find((link) => !link.classList.contains('is-current'));

    checkContrast('the dropdown label', label && getComputedStyle(label), backgroundOf(summary));
    checkContrast('the dropdown chevron', getComputedStyle(summary, '::after'), backgroundOf(summary));
    checkContrast('the current page title', current && getComputedStyle(current), backgroundOf(summary));
    if (!selected) fail('no dropdown link is marked as the current page');
    if (inactive) checkContrast('a dropdown link', getComputedStyle(inactive), backgroundOf(inactive));
    if (selected) checkContrast('the selected dropdown link', getComputedStyle(selected), backgroundOf(selected));
  };

  const checkStrip = (pageWidth) => {
    const strip = document.querySelector('.docs-nav > nav');
    const dropdown = document.querySelector('.docs-nav-dropdown');

    if (!strip) {
      fail('the sidebar link strip is missing');
      return;
    }
    if (getComputedStyle(strip).display === 'none') {
      fail(`the sidebar link strip is hidden at ${requested}px`);
    }
    if (dropdown && getComputedStyle(dropdown).display !== 'none') {
      fail(`the phone dropdown is still shown at ${requested}px`);
    }

    const rows = Array.from(strip.querySelectorAll('a[href]'));
    if (rows.length === 0) fail('the sidebar link strip has no rows');
    checkTouchTargets('sidebar row', rows);

    if (strip.scrollWidth > strip.clientWidth + 1) fail('the sidebar link strip clips its rows');
    if (strip.scrollHeight > strip.clientHeight + 1) fail('the sidebar link strip clips its rows vertically');
    checkInsideViewport('the sidebar link strip', strip.getBoundingClientRect(), pageWidth);

    rows.forEach((row, index) => {
      const rect = row.getBoundingClientRect();
      if (rect.width < 2) fail(`sidebar row ${index + 1} has no rendered width`);
      checkInsideViewport(`sidebar row ${index + 1}`, rect, pageWidth);
    });

    // Wrapping is fine; landing on top of each other is not.
    for (let first = 0; first < rows.length; first += 1) {
      const a = rows[first].getBoundingClientRect();
      for (let second = first + 1; second < rows.length; second += 1) {
        const b = rows[second].getBoundingClientRect();
        if (a.left < b.right - 1 && b.left < a.right - 1 &&
            a.top < b.bottom - 1 && b.top < a.bottom - 1) {
          fail(`sidebar row ${first + 1} overlaps sidebar row ${second + 1}`);
        }
      }
    }
  };

  const run = () => {
    const root = document.documentElement;
    const pageWidth = root.clientWidth;
    const viewport = window.innerWidth;
    const phone = requested <= 640;

    if (viewport !== requested) fail(`viewport is ${viewport}px, expected ${requested}px`);
    if (root.scrollWidth > pageWidth + 1) fail('the docs page scrolls horizontally');

    if (phone) checkPhone(pageWidth);
    else checkStrip(pageWidth);

    const scheme = window.matchMedia('(prefers-color-scheme: dark)').matches ? 'dark' : 'light';
    const id = `docs-dropdown-result-${requested}-${scheme}`;
    const resultDocument = window.parent !== window ? window.parent.document : document;
    let result = resultDocument.getElementById(id);
    if (!result) {
      result = resultDocument.createElement('pre');
      result.id = id;
      resultDocument.body.appendChild(result);
    }
    result.hidden = true;
    const surface = phone ? 'phone dropdown' : 'sidebar link strip';
    result.textContent = failures.length > 0
      ? `FAIL: ${failures.join('; ')}`
      : `PASS: the ${surface} holds at ${requested}px in ${scheme} mode`;
  };

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', run);
  } else {
    run();
  }
})();
