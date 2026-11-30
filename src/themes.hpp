// Site themes: named palettes/typography (styles) and background textures
// (patterns). A build writes the chosen combination to <output>/theme.css and
// links it from every page, so the choice works with any template set.
#pragma once

#include <string>
#include <vector>

namespace sg {

struct ThemePreset {
    std::string id;     // config value, e.g. "corporate"
    std::string label;  // display name, e.g. "Corporate"
};

// A style's palette as 0xRRGGBB values, for previewing it.
struct ThemePalette {
    unsigned int bg = 0, fg = 0, muted = 0, accent = 0, line = 0, surface = 0;
};

struct ThemeSwatch {
    ThemePalette light;
    ThemePalette dark;
};

const std::vector<ThemePreset>& themeStyles();
const std::vector<ThemePreset>& themePatterns();
// How the paper pattern draws its margin rule.
const std::vector<ThemePreset>& themePaperMargins();
ThemeSwatch themeSwatch(const std::string& styleId);

bool isKnownStyle(const std::string& id);
bool isKnownPattern(const std::string& id);
bool isKnownPaperMargin(const std::string& id);

// Display name for an id, or the id itself when it is unknown.
std::string styleLabel(const std::string& id);
std::string patternLabel(const std::string& id);
std::string paperMarginLabel(const std::string& id);

// The stylesheet written to the output directory. The paper pattern draws its
// margin in the style's accent; "red" keeps the classic fixed red instead, and
// grid is the small-square size in pixels.
std::string themeCss(const std::string& styleId, const std::string& patternId,
                     const std::string& marginId = "accent", int grid = 24);

// JS payload with every style's light and dark custom properties, generated
// from the same style table as theme.css for pages that preview palettes.
std::string palettesJs();

// Inserts the stylesheet link and the data-style/data-pattern attributes into a
// rendered document. Documents without a head or html tag are returned as-is.
std::string decorateDocument(std::string html, const std::string& styleId,
                             const std::string& patternId);

}  // namespace sg
