// Guards the theme gallery's snippets: the CLI command and the statigen.toml
// block beside it must follow the style and pattern previews, and return to the
// site's own values when both previews are reset. tests/gallery_responsive_test.sh
// injects this file into the built home page and loads it with
// ?theme-snippet-check=1; everywhere else it stays idle.
(() => {
  'use strict';

  if (!new URLSearchParams(window.location.search).has('theme-snippet-check')) return;

  const failures = [];
  const fail = (message) => failures.push(message);

  const value = (id) => {
    const element = document.getElementById(id);
    if (!element) {
      fail(`#${id} is missing`);
      return null;
    }
    return element.textContent.trim();
  };

  const snippet = (id) => {
    const element = document.getElementById(id);
    if (!element) return null;
    const code = element.closest('code');
    if (!code) {
      fail(`#${id} is not inside a code snippet`);
      return null;
    }
    return code.textContent.replace(/\s+/g, ' ').trim();
  };

  const shows = (label, id, wanted) => {
    const text = snippet(id);
    if (text !== null && !text.includes(wanted)) {
      fail(`${label} does not show ${wanted} (it reads "${text}")`);
    }
  };

  const click = (selector) => {
    const element = document.querySelector(selector);
    if (!element) {
      fail(`${selector} is missing`);
      return null;
    }
    element.click();
    return element;
  };

  const compare = (label, actual, wanted) => {
    if (actual !== null && actual !== wanted) {
      fail(`${label} shows "${actual}", expected "${wanted}"`);
    }
  };

  const run = () => {
    const root = document.documentElement;
    const siteStyle = root.dataset.style || 'default';
    const sitePattern = root.dataset.pattern || 'none';

    // Both snippets start at the site's own values.
    shows('the build snippet', 'build-style-command', `--style ${siteStyle}`);
    shows('the build snippet', 'build-pattern-command', `--pattern ${sitePattern}`);
    shows('the statigen.toml snippet', 'toml-style-command', `style = "${siteStyle}"`);
    shows('the statigen.toml snippet', 'toml-pattern-command', `pattern = "${sitePattern}"`);

    const styleCard = Array.from(document.querySelectorAll('.palette li[data-style]'))
      .find((card) => card.dataset.style !== siteStyle && card.dataset.style !== 'default');
    const patternCard = Array.from(document.querySelectorAll('.pattern-card[data-pattern]'))
      .find((card) => card.dataset.pattern !== sitePattern && card.dataset.pattern !== 'none');
    if (!styleCard) fail(`no style other than "${siteStyle}" is available to preview`);
    if (!patternCard) fail(`no pattern other than "${sitePattern}" is available to preview`);

    // A preview moves both snippets to the previewed pair.
    if (styleCard) click(`.palette li[data-style="${styleCard.dataset.style}"]`);
    if (patternCard) click(`.pattern-card[data-pattern="${patternCard.dataset.pattern}"]`);

    const previewStyle = value('build-style-command');
    const previewPattern = value('build-pattern-command');
    if (styleCard) compare('the build snippet for style', previewStyle, styleCard.dataset.style);
    if (patternCard) compare('the build snippet for pattern', previewPattern, patternCard.dataset.pattern);
    compare('the statigen.toml snippet for style', value('toml-style-command'), previewStyle);
    compare('the statigen.toml snippet for pattern', value('toml-pattern-command'), previewPattern);

    // Resetting both previews returns the snippets to the site's own values.
    click('#palette-reset');
    click('#pattern-reset');

    compare('the build snippet after a reset', value('build-style-command'), siteStyle);
    compare('the statigen.toml snippet after a reset', value('toml-style-command'), siteStyle);
    const resetPattern = root.dataset.pattern || 'none';
    compare('the build snippet for pattern after a reset', value('build-pattern-command'), resetPattern);
    compare('the statigen.toml snippet for pattern after a reset', value('toml-pattern-command'), resetPattern);

    let result = document.getElementById('theme-snippet-result');
    if (!result) {
      result = document.createElement('pre');
      result.id = 'theme-snippet-result';
      document.body.appendChild(result);
    }
    result.hidden = true;
    result.textContent = failures.length > 0
      ? `FAIL: ${failures.join('; ')}`
      : 'PASS: the theme snippets follow the style and pattern previews';
  };

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', run);
  } else {
    run();
  }
})();
