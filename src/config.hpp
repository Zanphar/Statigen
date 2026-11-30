// Configuration (TOML-ish) and front matter (YAML-ish) parsing.
#pragma once

#include <string>
#include <vector>

#include "value.hpp"

namespace sg {

struct FrontMatter {
    bool present = false;
    std::string body;          // content without the front matter block
    Value data = Value::object();
    std::vector<std::string> errors;
};

// Splits `---` fenced front matter from a document body.
FrontMatter splitFrontMatter(const std::string& raw);

struct Config {
    // Site metadata
    std::string title = "Untitled Site";
    std::string description;
    std::string baseUrl;  // e.g. https://example.com (no trailing slash)
    std::string author;
    // Complete footer line, inserted as raw HTML. When absent, Site supplies a
    // default; an explicitly empty value hides the footer line.
    std::string copyright;
    std::string language = "en";
    std::string dateFormat = "MMMM D, YYYY";
    // Theme: a named style (palette and typography) plus a background pattern.
    std::string style = "default";
    std::string pattern = "none";
    // Margin colour of the paper pattern: "accent" follows the style, "red" is
    // the classic fixed red, and the grid is the small-square size in pixels.
    std::string paperMargin = "accent";
    int paperGrid = 24;

    // Layout
    std::string contentDir = "content";
    std::string outputDir = "build";
    std::string templatesDir = "templates";
    std::string staticDir = "static";
    std::string postsSection = "posts";
    std::string listTemplate = "list.html";
    std::string indexTemplate = "index.html";
    std::string feedPath = "feed.xml";
    std::string sitemapPath = "sitemap.xml";

    // Behaviour
    bool prettyUrls = true;
    bool minify = false;
    bool highlight = true;
    bool smartTypo = true;
    bool emoji = true;
    bool footnotes = true;
    bool tables = true;
    bool sitemap = true;
    bool feed = true;
    bool robots = true;
    bool tagPages = true;
    bool cleanOutput = true;
    // Write palettes.js with every style's custom properties. This is also
    // enabled automatically when the home template references the file.
    bool palettesJs = false;
    int feedCount = 20;
    int paginate = 0;

    int wordsPerMinute = 200;

    // Free-form config kept for templates (site.*).
    Value data = Value::object();
    std::vector<std::string> warnings;

    // Absolute URL for a site-relative path.
    std::string absolute(const std::string& path) const;
};

// Looks for statigen.toml / site.toml / config.toml under root.
bool loadConfig(const std::string& utf8Root, Config& cfg, std::string& error);

// True when root already holds a configuration file.
bool hasConfigFile(const std::string& utf8Root);

// Reads the stored `copyright` value; `present` is false when the key is
// absent (the site then uses its generated default line).
bool loadCopyrightSetting(const std::string& utf8Root, std::string& value, bool& present,
                          std::string& error);

// Writes the `copyright` key, or removes it when `value` is empty, keeping the
// rest of the configuration file intact.
bool saveCopyrightSetting(const std::string& utf8Root, const std::string& value, std::string& error);

// Parses "key = value" (separator '='), "[section]" headers, arrays, block
// lists and comments. `sep` ':' gives a YAML-ish dialect for front matter.
Value parseDataBlock(const std::string& text, char sep, std::vector<std::string>& errors);

}  // namespace sg
