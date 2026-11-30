(() => {
  "use strict";

  const failures = [];
  const requestedWidth = Number(new URLSearchParams(window.location.search).get("gallery-check"));
  const viewportWidth = window.innerWidth;

  const fail = (message) => failures.push(message);

  if (requestedWidth && requestedWidth !== viewportWidth) {
    fail(`browser viewport is ${viewportWidth}px, expected ${requestedWidth}px`);
  }

  const columnCount = (element) => {
    const columns = window.getComputedStyle(element).gridTemplateColumns;
    if (!columns || columns === "none") {
      return 0;
    }
    return columns.split(/\s+/).filter(Boolean).length;
  };

  const bounds = (element) => element.getBoundingClientRect();

  const intersects = (a, b) =>
    a.left < b.right - 1 &&
    b.left < a.right - 1 &&
    a.top < b.bottom - 1 &&
    b.top < a.bottom - 1;

  const checkCards = (selector, pageWidth) => {
    const cards = Array.from(document.querySelectorAll(selector));
    if (cards.length === 0) {
      fail(`${selector} has no cards`);
      return;
    }

    cards.forEach((card, index) => {
      const rect = bounds(card);
      if (rect.width < 2 || rect.height < 2) {
        fail(`${selector}[${index}] has no rendered area`);
      }
      if (rect.left < -1 || rect.right > pageWidth + 1) {
        fail(`${selector}[${index}] escapes the viewport horizontally`);
      }
      if (card.scrollWidth > card.clientWidth + 1) {
        fail(`${selector}[${index}] clips its contents`);
      }
    });

    for (let i = 0; i < cards.length; i += 1) {
      for (let j = i + 1; j < cards.length; j += 1) {
        if (intersects(bounds(cards[i]), bounds(cards[j]))) {
          fail(`${selector}[${i}] overlaps ${selector}[${j}]`);
        }
      }
    }
  };

  const themes = document.querySelector("#themes");
  const palette = document.querySelector("#themes .palette");
  const patterns = document.querySelector("#themes .pattern-gallery");

  if (!themes) {
    fail("#themes is missing");
  }
  if (!palette) {
    fail("#themes .palette is missing");
  }
  if (!patterns) {
    fail("#themes .pattern-gallery is missing");
  }

  if (palette && patterns) {
    const pageWidth = document.documentElement.clientWidth;
    if (document.documentElement.scrollWidth > pageWidth + 1 ||
        document.body.scrollWidth > pageWidth + 1) {
      fail("the page scrolls horizontally");
    }

    const paletteRect = bounds(palette);
    if (paletteRect.left < -1 || paletteRect.right > pageWidth + 1) {
      fail("the palette grid escapes the viewport");
    }

    const expectedPaletteColumns = viewportWidth > 380 ? 2 : 1;
    const actualPaletteColumns = columnCount(palette);
    if (actualPaletteColumns !== expectedPaletteColumns) {
      fail(`palette has ${actualPaletteColumns} columns, expected ${expectedPaletteColumns}`);
    }

    const patternColumns = columnCount(patterns);
    if (patternColumns !== 2) {
      fail(`pattern gallery has ${patternColumns} columns, expected 2`);
    }

    checkCards("#themes .palette li", pageWidth);
    checkCards("#themes .pattern-card", pageWidth);
  }

  const resultId = `result-${viewportWidth}`;
  const resultDocument = window.parent !== window ? window.parent.document : document;
  let result = resultDocument.getElementById(resultId);
  if (!result) {
    result = resultDocument.createElement("pre");
    result.id = resultId;
    resultDocument.body.appendChild(result);
  }
  result.hidden = true;
  result.textContent = failures.length > 0
    ? `FAIL: ${failures.join("; ")}`
    : `PASS: gallery layout holds at ${viewportWidth}px`;
})();