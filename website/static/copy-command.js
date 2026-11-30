// Copy buttons attached to command snippets. The command lives in data-copy so
// the button does not have to read around the code markup.
(() => {
  'use strict';

  const buttons = document.querySelectorAll('.copy-command[data-copy]');
  if (!buttons.length) return;

  const timers = new WeakMap();
  const defaultLabels = new WeakMap();

  function fallbackCopy(text) {
    const previousFocus = document.activeElement;
    const area = document.createElement('textarea');
    area.value = text;
    area.setAttribute('readonly', '');
    area.style.position = 'fixed';
    area.style.top = '-1000px';
    area.style.opacity = '0';
    document.body.appendChild(area);
    area.focus();
    area.select();
    let copied = false;
    try {
      copied = document.execCommand('copy');
    } catch (error) {
      copied = false;
    }
    area.remove();
    if (previousFocus && typeof previousFocus.focus === 'function') {
      previousFocus.focus();
    }
    return copied;
  }

  async function copyText(text) {
    if (navigator.clipboard && window.isSecureContext) {
      try {
        await navigator.clipboard.writeText(text);
        return true;
      } catch (error) {
        // Permission can be denied in embedded or private contexts; fall through.
      }
    }
    return fallbackCopy(text);
  }

  function showResult(button, state, label) {
    const defaultLabel = defaultLabels.get(button);
    clearTimeout(timers.get(button));
    button.classList.toggle('is-copied', state === 'copied');
    button.classList.toggle('is-failed', state === 'failed');
    button.textContent = label;
    button.setAttribute('aria-label', label);
    timers.set(button, window.setTimeout(() => {
      button.classList.remove('is-copied', 'is-failed');
      button.textContent = 'Copy';
      button.setAttribute('aria-label', defaultLabel);
    }, 1800));
  }

  for (const button of buttons) {
    defaultLabels.set(button, button.getAttribute('aria-label') || 'Copy command');
    button.addEventListener('click', async () => {
      const copied = await copyText(button.dataset.copy);
      showResult(button, copied ? 'copied' : 'failed', copied ? 'Copied' : 'Copy failed');
    });
  }
})();