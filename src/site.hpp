#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "common.hpp"
#include "config.hpp"
#include "markdown.hpp"
#include "template.hpp"
#include "value.hpp"

namespace sg {

namespace fs = std::filesystem;

struct BuildOptions {
    bool drafts = false;
    bool minify = false;
    bool verbose = false;
    bool checkLinks = false;
    std::string outputDir;  // overrides config when non-empty
    std::string style;      // overrides config when non-empty
    std::string pattern;
    std::string paperMargin;  // "accent" or "red"
    int paperGrid = 0;        // 8-64, overrides config when set
};

struct BuildStats {
    int pages = 0;
    int sections = 0;
    int tagPages = 0;
    int assets = 0;
    int outputs = 0;
    int warnings = 0;
    int brokenLinks = 0;
    double seconds = 0.0;
};

struct Page {
    fs::path source;
    std::string relative;   // content-relative path, e.g. "posts/hello.md"
    std::string section;    // first content folder, "" for root pages
    std::string slug;
    std::string title;
    std::string url;        // site-relative, e.g. "/posts/hello/"
    Value data = Value::object();
    std::string body;
    std::string html;
    MdResult md;
    std::vector<std::string> tags;
    DateTime date;
    DateTime updated;
    std::string templateName;
    std::string description;
    std::string excerpt;
    std::string cover;
    int weight = 0;
    bool draft = false;
    bool hasDate = false;
    bool sectionIndex = false;  // built from _index.md
    bool generated = false;     // synthesized section/tag listing
};

struct Tag {
    std::string name;
    std::string slug;
    std::vector<size_t> pages;
};

class Site {
public:
    Site(const std::string& root, const BuildOptions& options);

    bool load(std::string& error);
    bool build(std::string& error);

    const Config& config() const { return config_; }
    const BuildStats& stats() const { return stats_; }
    const std::vector<std::string>& warnings() const { return warnings_; }
    const std::vector<std::string>& notes() const { return notes_; }
    std::string outputDir() const { return toUtf8(outputDir_); }

private:
    void warn(const std::string& message);
    void note(const std::string& message);
    void scanContent();
    void parsePage(Page& page, const std::string& text);
    void sortAndGroup();
    void collectTags();

    std::string computeUrl(const Page& page, const std::string& directory, const std::string& stem) const;
    fs::path outputPathFor(const std::string& url) const;

    Value siteValue() const;
    Value pageSummary(const Page& page) const;
    Value pageValue(const Page& page) const;
    Value pageList(const std::vector<size_t>& indexes) const;
    Value tagValues(const Page& page) const;
    Value allTagsValue() const;
    Value sectionValue(const std::string& name) const;
    Value menuValue() const;
    Value paginatorValue(int number, int totalPages, int totalItems, int perPage,
                         const std::string& baseUrl) const;

    std::vector<size_t> contentIndexes() const;
    std::vector<size_t> postsIndexes() const;
    const Page* neighbour(const Page& page, int delta) const;
    bool homeReferencesPalettes() const;

    void buildPages();
    void buildSectionListings();
    void buildSectionListing(const std::string& section, const std::vector<size_t>& items,
                             const Page* explicitPage);
    void buildTagPages();
    void buildFeed();
    void buildSitemap();
    void buildRobots();
    void copyStatic();
    void checkInternalLinks();

    void prepareBindings();
    void renderPage(const Page& page, const std::vector<const Value*>& bindings,
                    const std::string& templateName);
    void writeUrl(const std::string& url, const std::string& content, const std::string& lastmod = {},
                  bool html = false);
    std::string fallbackDocument(const Page& page) const;

    fs::path root_;
    fs::path outputDir_;
    BuildOptions options_;
    Config config_;
    std::string styleId_ = "default";
    std::string patternId_ = "none";
    std::string paperMarginId_ = "accent";
    int paperGrid_ = 24;
    TemplateEngine templates_;

    std::vector<Page> pages_;
    std::map<std::string, std::vector<size_t>> sections_;
    std::map<std::string, size_t> sectionIndexPage_;
    std::vector<std::string> sectionOrder_;
    std::vector<Tag> tags_;
    std::map<std::string, size_t> tagLookup_;

    Value baseBindings_ = Value::object();
    std::map<std::string, Value> sectionBindings_;
    std::vector<std::pair<std::string, std::string>> writtenUrls_;  // url, lastmod
    BuildStats stats_;
    std::vector<std::string> warnings_;
    std::vector<std::string> notes_;
    std::string buildDate_;
    std::string buildDay_;
};

}  // namespace sg
