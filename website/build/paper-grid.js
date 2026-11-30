// The paper grid slider changes --paper-grid on the root, which the margin
// chips and the paper backdrop read when they draw their ruled lines.
(() => {
  'use strict';

  const slider = document.getElementById('paper-grid');
  const palette = document.querySelector('.palette');
  const output = document.getElementById('paper-grid-value');
  const commandValue = document.getElementById('paper-grid-command');
  const sample = document.querySelector('.grid-sample');
  if (!slider || !palette) return;

  function apply() {
    const grid = Number(slider.value) || 24;
    document.documentElement.style.setProperty('--paper-grid', String(grid));
    if (sample) sample.style.setProperty('--paper-grid', String(grid));
    if (output) output.textContent = grid + ' px';
    if (commandValue) commandValue.textContent = String(grid);
  }

  slider.addEventListener('input', apply);
  slider.addEventListener('change', apply);
  apply();
})();
