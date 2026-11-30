#include "site.hpp"

#include "themes.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <set>
#include <string>

#include "common.hpp"
#include "highlight.hpp"
#include "scaffold.hpp"

namespace sg {
namespace {

std::string prettify(const std::string& name) {
    std::string s = replaceAll(replaceAll(name, "-", " "), "_", " ");
    bool start = true;
    for (char& c : s) {
        if (std::isspace(static_cast<unsigned char>(c))) {
            start = true;
        } else if (start) {
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            start = false;
        }
    }
    return trim(s);
}

std::string truncateText(const std::string& text, size_t limit) {
    if (text.size() <= limit) return text;
    size_t cut = text.rfind(' ', limit);
    if (cut == std::string::npos || cut < limit / 2) cut = limit;
    std::string out = trimRight(text.substr(0, cut));
    if (!out.empty() && (out.back() == ',' || out.back() == '.' || out.back() == ';')) out.pop_back();
    return out + "\xE2\x80\xA6";
}

bool hasDatePrefix(const std::string& stem, DateTime& out, std::string& rest) {
    if (stem.size() < 12) return false;
    for (int i = 0; i < 10; ++i) {
        const char c = stem[static_cast<size_t>(i)];
        if (i == 4 || i == 7) {
            if (c != '-') return false;
        } else if (!std::isdigit(static_cast<unsigned char>(c))) {
            return false;
        }
    }
    if (stem[10] != '-' && stem[10] != '_') return false;
    const DateTime dt = parseDate(stem.substr(0, 10));
    if (!dt.valid) return false;
    out = dt;
    rest = stem.substr(11);
    return true;
}

std::string stripMoreMarkers(std::string body) {
    for (const char* marker : {"<!--more-->", "<!-- more -->", "<!--MORE-->"}) {
        body = replaceAll(body, marker, "");
    }
    return body;
}

}  // namespace

Site::Site(const std::string& root, const BuildOptions& options)
    : root_(toPath(root)), options_(options) {}

void Site::warn(const std::string& message) {
    warnings_.push_back(message);
    ++stats_.warnings;
}

void Site::note(const std::string& message) { notes_.push_back(message); }

bool Site::load(std::string& error) {
    if (!isDirectory(root_)) {
        error = "site directory not found: " + toUtf8(root_);
        return false;
    }
    if (!hasConfigFile(toUtf8(root_))) {
        // An empty or half-set-up folder becomes a starter site rather than an
        // error; only files that are missing are written.
        std::string createError;
        std::vector<std::string> created;
        if (!writeMissingScaffold(toUtf8(root_), createError, &created)) {
            error = createError;
            return false;
        }
        note("created " + std::to_string(created.size()) + " starter files in " +
             toUtf8(root_));
    }
    if (!loadConfig(toUtf8(root_), config_, error)) return false;

    for (const auto& warning : config_.warnings) warn(warning);
    config_.warnings.clear();

    if (options_.minify) config_.minify = true;
    if (!options_.outputDir.empty()) config_.outputDir = options_.outputDir;

    styleId_ = options_.style.empty() ? config_.style : options_.style;
    patternId_ = options_.pattern.empty() ? config_.pattern : options_.pattern;
    if (!isKnownStyle(styleId_)) {
        warn("unknown style \"" + styleId_ + "\", using default");
        styleId_ = "default";
    }
    if (!isKnownPattern(patternId_)) {
        warn("unknown pattern \"" + patternId_ + "\", using none");
        patternId_ = "none";
    }
    paperMarginId_ =
        options_.paperMargin.empty() ? config_.paperMargin : options_.paperMargin;
    if (paperMarginId_.empty()) paperMarginId_ = "accent";
    if (!isKnownPaperMargin(paperMarginId_)) {
        warn("unknown paper margin \"" + paperMarginId_ + "\", using accent");
        paperMarginId_ = "accent";
    }
    paperGrid_ = options_.paperGrid >= 8 && options_.paperGrid <= 64 ? options_.paperGrid
                                                                    : config_.paperGrid;
    if (paperGrid_ < 8 || paperGrid_ > 64) {
        warn("paper_grid " + std::to_string(paperGrid_) + " is outside 8-64, using 24");
        paperGrid_ = 24;
    }

    outputDir_ = root_ / toPath(config_.outputDir);
    if (trim(config_.outputDir).empty() || config_.outputDir == "." || config_.outputDir == "./") {
        error = "refusing to use the site root as output_dir";
        return false;
    }

    // Directories the build reads and copies; create whatever is absent.
    for (const std::string& dir : {config_.contentDir, config_.templatesDir, config_.staticDir}) {
        if (!trim(dir).empty()) ensureDir(root_ / toPath(dir));
    }

    templates_.loadDirectory(toUtf8(root_ / toPath(config_.templatesDir)));
    scanContent();
    if (!config_.palettesJs && homeReferencesPalettes()) config_.palettesJs = true;
    if (pages_.empty()) {
        warn("no content found in " + toUtf8(root_ / toPath(config_.contentDir)));
    }
    sortAndGroup();
    collectTags();
    return true;
}

bool Site::homeReferencesPalettes() const {
    for (const auto& page : pages_) {
        if (page.url == "/" && templates_.references(page.templateName, "palettes.js")) {
            return true;
        }
    }
    return false;
}

void Site::scanContent() {
    const fs::path contentDir = root_ / toPath(config_.contentDir);
    if (!isDirectory(contentDir)) {
        warn("content directory not found: " + toUtf8(contentDir));
        return;
    }
    for (const auto& file : listFilesRecursive(contentDir)) {
        const std::string ext = toLower(toUtf8(file.extension()));
        if (ext != ".md" && ext != ".markdown" && ext != ".html" && ext != ".htm") continue;

        const fs::path rel = fs::relative(file, contentDir);
        std::string relStr = toUtf8(rel);
        std::replace(relStr.begin(), relStr.end(), '\\', '/');

        bool skip = false;
        for (const auto& segment : split(relStr, '/')) {
            if (segment.empty()) continue;
            if (segment[0] == '.') {
                skip = true;
                break;
            }
            if (segment[0] == '_' && segment != "_index.md" && segment != "_index.markdown") {
                skip = true;
                break;
            }
        }
        if (skip) continue;

        Page page;
        page.source = file;
        page.relative = relStr;
        parsePage(page, readFile(file));
        if (page.draft && !options_.drafts) continue;
        pages_.push_back(std::move(page));
    }
}

void Site::parsePage(Page& page, const std::string& text) {
    FrontMatter fm = splitFrontMatter(text);
    for (const auto& issue : fm.errors) warn(page.relative + ": " + issue);
    page.data = fm.data;
    page.body = stripMoreMarkers(fm.body);

    const std::string ext = toLower(toUtf8(page.source.extension()));
    const bool isMarkdown = (ext == ".md" || ext == ".markdown");

    MdOptions md;
    md.highlight = config_.highlight;
    md.smart = config_.smartTypo;
    md.emoji = config_.emoji;
    md.footnotes = config_.footnotes;
    md.tables = config_.tables;
    md.taskLists = true;
    md.anchors = true;
    md.autolinkBare = true;

    if (isMarkdown) {
        page.md = renderMarkdown(page.body, md);
        page.html = page.md.html;
    } else {
        page.html = page.body;
        page.md.plain = decodeEntities(stripTags(page.body));
        page.md.words = static_cast<int>(splitWhitespace(page.md.plain).size());
    }

    // Split directory / stem.
    const size_t slash = page.relative.find_last_of('/');
    const std::string dir = (slash == std::string::npos) ? std::string() : page.relative.substr(0, slash);
    std::string filename = (slash == std::string::npos) ? page.relative : page.relative.substr(slash + 1);
    const size_t dot = filename.find_last_of('.');
    std::string stem = (dot == std::string::npos) ? filename : filename.substr(0, dot);

    DateTime fileDate;
    std::string strippedStem = stem;
    if (hasDatePrefix(stem, fileDate, strippedStem)) stem = strippedStem;

    // Dates.
    const std::string dateText = page.data.getString("date");
    if (!dateText.empty()) page.date = parseDate(dateText);
    if (!page.date.valid) page.date = fileDate;
    const std::string updatedText = page.data.getString("updated");
    if (!updatedText.empty()) page.updated = parseDate(updatedText);
    if (!page.updated.valid) page.updated = page.date;
    page.hasDate = page.date.valid;

    // Section.
    page.section = dir.empty() ? std::string() : split(dir, '/')[0];

    // Slug.
    page.slug = page.data.getString("slug");
    if (page.slug.empty()) {
        if (stem == "_index" || stem == "index") {
            page.slug = dir.empty() ? "index" : slugify(split(dir, '/').back());
            if (page.slug.empty()) page.slug = "index";
        } else {
            page.slug = slugify(stem);
        }
    }
    if (page.slug.empty()) page.slug = "index";

    page.sectionIndex = (stem == "_index");
    page.url = computeUrl(page, dir, stem);

    // Title.
    page.title = page.data.getString("title");
    if (page.title.empty()) {
        for (const auto& heading : page.md.headings) {
            if (heading.level <= 2) {
                page.title = decodeEntities(stripTags(heading.html));
                break;
            }
        }
    }
    if (page.title.empty()) page.title = prettify(stem == "_index" ? page.slug : stem);

    page.description = page.data.getString("description");
    if (page.description.empty()) page.description = page.data.getString("summary");
    page.cover = page.data.getString("cover");
    if (page.cover.empty()) page.cover = page.data.getString("image");
    page.draft = page.data.getBool("draft", false);
    page.weight = static_cast<int>(page.data.getInt("weight", 0));

    // Tags.
    if (const Value* tv = page.data.get("tags")) {
        if (tv->isArray()) {
            for (const auto& item : tv->items()) {
                const std::string name = trim(item.str());
                if (!name.empty()) page.tags.push_back(name);
            }
        } else if (tv->isString()) {
            for (const auto& part : split(tv->str(), ',')) {
                const std::string name = trim(part);
                if (!name.empty()) page.tags.push_back(name);
            }
        }
        std::set<std::string> seen;
        std::vector<std::string> unique;
        for (const auto& t : page.tags) {
            if (seen.insert(toLower(t)).second) unique.push_back(t);
        }
        page.tags = unique;
    }

    // Excerpt.
    const std::string explicitExcerpt = page.data.getString("excerpt");
    if (!explicitExcerpt.empty()) {
        page.excerpt = explicitExcerpt;
    } else if (!page.description.empty()) {
        page.excerpt = page.description;
    } else {
        page.excerpt = truncateText(page.md.plain, 220);
    }

    // Template.
    page.templateName = page.data.getString("layout");
    if (page.templateName.empty()) page.templateName = page.data.getString("template");
    if (page.templateName.empty()) {
        if (page.sectionIndex) {
            page.templateName = config_.listTemplate;
        } else if (dir.empty() && (stem == "index" || stem == "_index") && templates_.has("index.html")) {
            page.templateName = "index.html";
        } else if (!config_.postsSection.empty() && page.section == config_.postsSection) {
            page.templateName = "post.html";
        } else {
            page.templateName = "page.html";
        }
    }
}

std::string Site::computeUrl(const Page& page, const std::string& dir, const std::string& stem) const {
    const std::string permalink = page.data.getString("permalink");
    if (!permalink.empty()) return permalink;

    const bool isIndexFile = (stem == "index" || stem == "_index");
    if (page.sectionIndex) {
        return dir.empty() ? "/" : ("/" + dir + "/");
    }
    if (isIndexFile) {
        return dir.empty() ? "/" : ("/" + dir + "/");
    }
    if (config_.prettyUrls) {
        return dir.empty() ? ("/" + page.slug + "/") : ("/" + dir + "/" + page.slug + "/");
    }
    return dir.empty() ? ("/" + page.slug + ".html") : ("/" + dir + "/" + page.slug + ".html");
}

fs::path Site::outputPathFor(const std::string& url) const {
    std::string path = url;
    if (!path.empty() && path.front() == '/') path.erase(path.begin());
    if (path.empty()) {
        path = "index.html";
    } else if (path.back() == '/') {
        path += "index.html";
    } else {
        const size_t slash = path.find_last_of('/');
        const std::string file = (slash == std::string::npos) ? path : path.substr(slash + 1);
        if (file.find('.') == std::string::npos) path += "/index.html";
    }
    return outputDir_ / toPath(path);
}

void Site::sortAndGroup() {
    std::stable_sort(pages_.begin(), pages_.end(), [](const Page& a, const Page& b) {
        const std::int64_t ta = a.hasDate ? toUnixSeconds(a.date) : 0;
        const std::int64_t tb = b.hasDate ? toUnixSeconds(b.date) : 0;
        if (ta != tb) return ta > tb;
        return a.title < b.title;
    });

    sections_.clear();
    sectionIndexPage_.clear();
    sectionOrder_.clear();
    for (size_t i = 0; i < pages_.size(); ++i) {
        if (pages_[i].sectionIndex) {
            sectionIndexPage_[pages_[i].section] = i;
            if (sections_.find(pages_[i].section) == sections_.end()) sections_[pages_[i].section];
            continue;
        }
        auto& list = sections_[pages_[i].section];
        if (list.empty() && std::find(sectionOrder_.begin(), sectionOrder_.end(), pages_[i].section) ==
                                 sectionOrder_.end()) {
            sectionOrder_.push_back(pages_[i].section);
        }
        list.push_back(i);
    }
    std::sort(sectionOrder_.begin(), sectionOrder_.end());
}

void Site::collectTags() {
    tags_.clear();
    tagLookup_.clear();
    for (size_t i = 0; i < pages_.size(); ++i) {
        if (pages_[i].sectionIndex) continue;
        for (const auto& name : pages_[i].tags) {
            const std::string slug = slugify(name);
            if (slug.empty()) continue;
            auto it = tagLookup_.find(slug);
            if (it == tagLookup_.end()) {
                Tag tag;
                tag.name = name;
                tag.slug = slug;
                tag.pages.push_back(i);
                tagLookup_[slug] = tags_.size();
                tags_.push_back(std::move(tag));
            } else {
                tags_[it->second].pages.push_back(i);
            }
        }
    }
    std::sort(tags_.begin(), tags_.end(), [](const Tag& a, const Tag& b) { return a.name < b.name; });
    // Rebuild the lookup after sorting.
    tagLookup_.clear();
    for (size_t i = 0; i < tags_.size(); ++i) tagLookup_[tags_[i].slug] = i;
    // Fix page indexes after sorting.
    std::vector<Tag> sorted = tags_;
    for (auto& tag : sorted) std::sort(tag.pages.begin(), tag.pages.end());
    tags_ = sorted;
}

// ------------------------------------------------------------------ contexts
Value Site::pageSummary(const Page& page) const {
    Value v = Value::object();
    for (const auto& kv : page.data.entries()) v.set(kv.first, kv.second);
    v.set("title", page.title);
    v.set("url", page.url);
    v.set("permalink", config_.absolute(page.url));
    v.set("section", page.section);
    v.set("slug", page.slug);
    v.set("date", page.hasDate ? dateDay(page.date) : "");
    v.set("date_iso", page.hasDate ? dateISO(page.date) : "");
    v.set("date_display", page.hasDate ? formatDate(page.date, config_.dateFormat) : "");
    v.set("date_day", page.hasDate ? dateDay(page.date) : "");
    v.set("date_year", page.hasDate ? page.date.year : 0);
    v.set("updated_iso", page.updated.valid ? dateISO(page.updated) : "");
    v.set("description", page.description);
    v.set("excerpt", page.excerpt);
    v.set("summary", page.excerpt);
    v.set("tags", tagValues(page));
    Value names = Value::array();
    for (const auto& t : page.tags) names.push(t);
    v.set("tag_names", names);
    v.set("words", page.md.words);
    v.set("reading_time", std::max(1, page.md.words / std::max(1, config_.wordsPerMinute)));
    v.set("draft", page.draft);
    v.set("weight", page.weight);
    if (!page.cover.empty()) v.set("cover", page.cover);
    return v;
}

Value Site::tagValues(const Page& page) const {
    Value arr = Value::array();
    for (const auto& name : page.tags) {
        Value t = Value::object();
        t.set("name", name);
        t.set("slug", slugify(name));
        t.set("url", "/tags/" + slugify(name) + "/");
        arr.push(std::move(t));
    }
    return arr;
}

Value Site::pageValue(const Page& page) const {
    Value v = pageSummary(page);
    v.set("content", page.html);
    v.set("toc", page.md.toc);
    Value headings = Value::array();
    for (const auto& h : page.md.headings) {
        Value hv = Value::object();
        hv.set("level", h.level);
        hv.set("id", h.id);
        hv.set("text", h.text);
        hv.set("html", h.html);
        headings.push(std::move(hv));
    }
    v.set("headings", headings);
    v.set("is_section", page.sectionIndex);
    if (page.sectionIndex) {
        const auto it = sections_.find(page.section);
        if (it != sections_.end()) v.set("pages", pageList(it->second));
        v.set("count", it == sections_.end() ? 0 : static_cast<long long>(it->second.size()));
    }
    if (const Page* newer = neighbour(page, -1)) v.set("next", pageSummary(*newer));
    if (const Page* older = neighbour(page, 1)) v.set("prev", pageSummary(*older));
    return v;
}

const Page* Site::neighbour(const Page& page, int delta) const {
    const auto it = sections_.find(page.section);
    if (it == sections_.end()) return nullptr;
    const auto& list = it->second;
    for (size_t i = 0; i < list.size(); ++i) {
        if (&pages_[list[i]] != &page) continue;
        const long long target = static_cast<long long>(i) + delta;
        if (target < 0 || target >= static_cast<long long>(list.size())) return nullptr;
        return &pages_[static_cast<size_t>(target)];
    }
    return nullptr;
}

Value Site::pageList(const std::vector<size_t>& indexes) const {
    Value arr = Value::array();
    for (const size_t i : indexes) {
        if (i < pages_.size()) arr.push(pageSummary(pages_[i]));
    }
    return arr;
}

Value Site::allTagsValue() const {
    Value arr = Value::array();
    for (const auto& tag : tags_) {
        Value t = Value::object();
        t.set("name", tag.name);
        t.set("slug", tag.slug);
        t.set("url", "/tags/" + tag.slug + "/");
        t.set("count", static_cast<long long>(tag.pages.size()));
        arr.push(std::move(t));
    }
    return arr;
}

Value Site::sectionValue(const std::string& name) const {
    Value v = Value::object();
    const auto it = sections_.find(name);
    const std::vector<size_t> empty;
    const auto& items = (it == sections_.end()) ? empty : it->second;
    v.set("name", name);
    v.set("url", name.empty() ? "/" : ("/" + name + "/"));
    v.set("count", static_cast<long long>(items.size()));
    v.set("pages", pageList(items));
    std::string title = name.empty() ? std::string("Home") : prettify(name);
    std::string description;
    const auto idx = sectionIndexPage_.find(name);
    if (idx != sectionIndexPage_.end()) {
        const Page& p = pages_[idx->second];
        if (!p.title.empty()) title = p.title;
        if (!p.description.empty()) description = p.description;
    }
    v.set("title", title);
    v.set("description", description);
    return v;
}

Value Site::menuValue() const {
    struct Item {
        std::string title;
        std::string url;
        std::string label;
        int weight;
    };
    std::vector<Item> items;
    for (const auto& page : pages_) {
        const Value* menu = page.data.get("menu");
        if (!menu || !menu->truthy()) continue;
        Item item;
        item.title = page.title;
        item.url = page.url;
        item.label = menu->isString() && !menu->str().empty() ? menu->str() : page.title;
        if (page.data.has("menu_title")) item.label = page.data.getString("menu_title");
        item.weight = static_cast<int>(page.data.getInt("menu_order", page.weight));
        items.push_back(std::move(item));
    }
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
        if (a.weight != b.weight) return a.weight < b.weight;
        return a.title < b.title;
    });
    Value arr = Value::array();
    for (const auto& item : items) {
        Value v = Value::object();
        v.set("title", item.title);
        v.set("label", item.label);
        v.set("url", item.url);
        v.set("permalink", config_.absolute(item.url));
        arr.push(std::move(v));
    }
    return arr;
}

Value Site::siteValue() const {
    Value s = Value::object();
    s.set("title", config_.title);
    s.set("description", config_.description);
    s.set("url", config_.baseUrl);
    s.set("base_url", config_.baseUrl);
    s.set("author", config_.author);
    std::string copyright = config_.copyright;
    if (!config_.data.has("copyright")) {
        copyright = "Copyright &copy; ";
        if (buildDay_.size() >= 4) copyright += buildDay_.substr(0, 4) + " ";
        copyright += htmlEscape(config_.title) + ". All rights reserved.";
    }
    s.set("copyright", copyright);
    s.set("language", config_.language);
    s.set("generator", kGenerator);
    s.set("version", kVersion);
    s.set("style", styleId_);
    s.set("pattern", patternId_);
    s.set("style_label", styleLabel(styleId_));
    s.set("pattern_label", patternLabel(patternId_));
    s.set("build_date", buildDate_);
    s.set("build_day", buildDay_);
    s.set("menu", menuValue());
    s.set("tags", allTagsValue());
    s.set("page_count", static_cast<long long>(contentIndexes().size()));
    s.set("feed_url", config_.feed ? ("/" + config_.feedPath) : "");
    s.set("sitemap_url", config_.sitemap ? ("/" + config_.sitemapPath) : "");

    Value sections = Value::array();
    for (const auto& name : sectionOrder_) sections.push(sectionValue(name));
    s.set("sections", sections);

    if (config_.data.isObject()) {
        for (const auto& kv : config_.data.entries()) {
            if (!s.has(kv.first)) s.set(kv.first, kv.second);
        }
    }
    return s;
}

Value Site::paginatorValue(int number, int totalPages, int totalItems, int perPage,
                           const std::string& baseUrl) const {
    Value v = Value::object();
    v.set("page", number);
    v.set("page_number", number);
    v.set("total_pages", totalPages);
    v.set("total_items", totalItems);
    v.set("per_page", perPage);
    v.set("is_first", number <= 1);
    v.set("is_last", number >= totalPages);
    const std::string base = baseUrl.empty() ? "/" : baseUrl;
    auto pageUrl = [&](int n) {
        if (n <= 1) return base;
        std::string b = base;
        if (b.empty() || b.back() != '/') b += '/';
        return b + "page/" + std::to_string(n) + "/";
    };
    v.set("url", pageUrl(number));
    if (number > 1) v.set("prev_url", pageUrl(number - 1));
    if (number < totalPages) v.set("next_url", pageUrl(number + 1));
    v.set("first_url", baseUrl);
    Value links = Value::array();
    for (int n = 1; n <= totalPages; ++n) {
        Value l = Value::object();
        l.set("number", n);
        l.set("url", pageUrl(n));
        l.set("current", n == number);
        links.push(std::move(l));
    }
    v.set("links", links);
    return v;
}

std::vector<size_t> Site::contentIndexes() const {
    std::vector<size_t> out;
    for (size_t i = 0; i < pages_.size(); ++i) {
        if (!pages_[i].sectionIndex) out.push_back(i);
    }
    return out;
}

std::vector<size_t> Site::postsIndexes() const {
    std::vector<size_t> out;
    if (config_.postsSection.empty()) return contentIndexes();
    const auto it = sections_.find(config_.postsSection);
    if (it == sections_.end()) return out;
    for (const size_t i : it->second) {
        if (!pages_[i].sectionIndex) out.push_back(i);
    }
    return out;
}

// ------------------------------------------------------------------- writing
void Site::writeUrl(const std::string& url, const std::string& content, const std::string& lastmod,
                    bool html) {
    std::string out = content;
    if (config_.minify) {
        out = minifyHtml(content);
    } else if (html) {
        out = prettyHtml(content);
    }
    const fs::path path = outputPathFor(url);
    if (writeFileIfChanged(path, out)) ++stats_.outputs;
    if ((endsWith(url, "/") || endsWith(toLower(url), ".html")) && url != "/404.html") {
        writtenUrls_.emplace_back(url, lastmod.empty() ? buildDay_ : lastmod);
    }
}

std::string Site::fallbackDocument(const Page& page) const {
    const std::string title = page.title;
    const std::string body = page.html;
    std::string html = "<!doctype html>\n<html lang=\"" + htmlEscape(config_.language) + "\">\n<head>\n";
    html += "<meta charset=\"utf-8\">\n<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n";
    html += "<title>" + htmlEscape(title) + " &middot; " + htmlEscape(config_.title) + "</title>\n";
    html += "</head>\n<body>\n<main>\n<h1>" + htmlEscape(title) + "</h1>\n";
    html += body;
    html += "\n</main>\n</body>\n</html>\n";
    return html;
}

void Site::prepareBindings() {
    baseBindings_ = Value::object();
    baseBindings_.set("site", siteValue());
    baseBindings_.set("pages", pageList(contentIndexes()));
    baseBindings_.set("posts", pageList(postsIndexes()));
    baseBindings_.set("tags", allTagsValue());

    sectionBindings_.clear();
    std::set<std::string> names(sectionOrder_.begin(), sectionOrder_.end());
    names.insert(std::string());
    for (const auto& name : names) {
        Value wrapper = Value::object();
        wrapper.set("section", sectionValue(name));
        sectionBindings_[name] = std::move(wrapper);
    }
}

void Site::renderPage(const Page& page, const std::vector<const Value*>& bindings,
                      const std::string& templateName) {
    std::string html;
    if (!templates_.has(templateName)) {
        warn("template \"" + templateName + "\" not found for " + page.url + " (used built-in fallback)");
        html = fallbackDocument(page);
    } else {
        html = templates_.renderStack(templateName, bindings);
    }
    if (html.empty()) warn("empty output for " + page.url);
    html = decorateDocument(html, styleId_, patternId_);
    writeUrl(page.url, html, page.hasDate ? dateDay(page.date) : buildDay_, true);
}

void Site::buildPages() {
    prepareBindings();
    for (const size_t i : contentIndexes()) {
        const Page& page = pages_[i];
        Value ctx = Value::object();
        ctx.set("page", pageValue(page));

        std::vector<const Value*> bindings{&ctx};
        const auto section = sectionBindings_.find(page.section);
        if (section != sectionBindings_.end()) bindings.push_back(&section->second);
        bindings.push_back(&baseBindings_);
        renderPage(page, bindings, page.templateName);
        ++stats_.pages;
    }
}

void Site::buildSectionListings() {
    for (const auto& name : sectionOrder_) {
        if (name.empty()) continue;  // the root page owns "/"
        const auto it = sections_.find(name);
        if (it == sections_.end() || it->second.empty()) continue;
        const Page* explicitPage = nullptr;
        const auto idx = sectionIndexPage_.find(name);
        if (idx != sectionIndexPage_.end()) explicitPage = &pages_[idx->second];
        buildSectionListing(name, it->second, explicitPage);
    }
}

void Site::buildSectionListing(const std::string& section, const std::vector<size_t>& items,
                               const Page* explicitPage) {
    const int perPage = std::max(0, config_.paginate);
    const int total = static_cast<int>(items.size());
    const int totalPages = (perPage > 0) ? std::max(1, (total + perPage - 1) / perPage) : 1;

    for (int number = 1; number <= totalPages; ++number) {
        Page listing;
        std::string baseUrl;
        if (explicitPage) {
            listing = *explicitPage;
            baseUrl = explicitPage->url;
        } else {
            listing.generated = true;
            listing.section = section;
            listing.title = section.empty() ? "Home" : prettify(section);
            listing.url = section.empty() ? "/" : ("/" + section + "/");
            listing.templateName = config_.listTemplate;
            listing.sectionIndex = true;
            baseUrl = listing.url;
        }
        if (number > 1) {
            std::string b = baseUrl;
            if (b.empty() || b.back() != '/') b += '/';
            listing.url = b + "page/" + std::to_string(number) + "/";
        }

        std::vector<size_t> slice;
        if (perPage > 0) {
            const int begin = (number - 1) * perPage;
            const int end = std::min(total, begin + perPage);
            for (int i = begin; i < end; ++i) slice.push_back(items[static_cast<size_t>(i)]);
        } else {
            slice = items;
        }

        Value ctx = Value::object();
        ctx.set("page", pageValue(listing));
        Value pagesWrap = Value::object();
        pagesWrap.set("pages", pageList(slice));
        Value paginatorWrap = Value::object();

        std::vector<const Value*> bindings{&ctx, &pagesWrap};
        const auto sectionBinding = sectionBindings_.find(section);
        if (sectionBinding != sectionBindings_.end()) bindings.push_back(&sectionBinding->second);
        if (perPage > 0) {
            paginatorWrap.set("paginator", paginatorValue(number, totalPages, total, perPage, baseUrl));
            bindings.push_back(&paginatorWrap);
        }
        bindings.push_back(&baseBindings_);
        renderPage(listing, bindings, listing.templateName);
        ++stats_.sections;
    }
}

void Site::buildTagPages() {
    if (!config_.tagPages || tags_.empty()) return;

    // Tag index.
    Page index;
    index.generated = true;
    index.title = "Tags";
    index.url = "/tags/";
    index.templateName = templates_.has("tags.html") ? "tags.html" : config_.listTemplate;
    Value ctxIndex = Value::object();
    ctxIndex.set("page", pageValue(index));
    const std::vector<const Value*> indexBindings{&ctxIndex, &baseBindings_};
    renderPage(index, indexBindings, index.templateName);
    ++stats_.tagPages;

    for (const auto& tag : tags_) {
        Page page;
        page.generated = true;
        page.title = tag.name;
        page.url = "/tags/" + tag.slug + "/";
        page.templateName = config_.listTemplate;
        page.tags.push_back(tag.name);
        Value tagObj = Value::object();
        tagObj.set("name", tag.name);
        tagObj.set("slug", tag.slug);
        tagObj.set("url", page.url);
        tagObj.set("count", static_cast<long long>(tag.pages.size()));

        Value ctx = Value::object();
        ctx.set("page", pageValue(page));
        Value pagesWrap = Value::object();
        pagesWrap.set("pages", pageList(tag.pages));
        Value tagWrap = Value::object();
        tagWrap.set("tag", tagObj);
        const std::vector<const Value*> bindings{&ctx, &pagesWrap, &tagWrap, &baseBindings_};
        renderPage(page, bindings, page.templateName);
        ++stats_.tagPages;
    }
}

void Site::buildFeed() {
    if (!config_.feed) return;
    std::vector<size_t> items = postsIndexes();
    if (items.empty()) {
        for (const size_t i : contentIndexes()) {
            if (pages_[i].hasDate) items.push_back(i);
        }
        std::sort(items.begin(), items.end(), [&](size_t a, size_t b) {
            return toUnixSeconds(pages_[a].date) > toUnixSeconds(pages_[b].date);
        });
    }
    const int limit = std::max(1, config_.feedCount);
    if (static_cast<int>(items.size()) > limit) items.resize(static_cast<size_t>(limit));

    std::string updatedIso = buildDate_;
    if (!items.empty() && pages_[items.front()].hasDate) updatedIso = dateISO(pages_[items.front()].date);

    std::string xml = "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n";
    xml += "<feed xmlns=\"http://www.w3.org/2005/Atom\">\n";
    xml += "  <title type=\"text\">" + xmlEscape(config_.title) + "</title>\n";
    if (!config_.description.empty())
        xml += "  <subtitle type=\"text\">" + xmlEscape(config_.description) + "</subtitle>\n";
    const std::string home = config_.absolute("/");
    const std::string self = config_.absolute("/" + config_.feedPath);
    xml += "  <link rel=\"self\" type=\"application/atom+xml\" href=\"" + xmlEscape(self) + "\"/>\n";
    xml += "  <link rel=\"alternate\" type=\"text/html\" href=\"" + xmlEscape(home) + "\"/>\n";
    xml += "  <id>" + xmlEscape(home) + "</id>\n";
    xml += "  <updated>" + updatedIso + "</updated>\n";
    if (!config_.author.empty())
        xml += "  <author><name>" + xmlEscape(config_.author) + "</name></author>\n";
    xml += "  <generator uri=\"https://github.com/Zanphar/statigen\">Statigen " + std::string(kVersion) +
           "</generator>\n";

    for (const size_t i : items) {
        const Page& page = pages_[i];
        const std::string link = config_.absolute(page.url);
        const std::string published = page.hasDate ? dateISO(page.date) : buildDate_;
        xml += "  <entry>\n";
        xml += "    <title type=\"text\">" + xmlEscape(page.title) + "</title>\n";
        xml += "    <link rel=\"alternate\" type=\"text/html\" href=\"" + xmlEscape(link) + "\"/>\n";
        xml += "    <id>" + xmlEscape(link) + "</id>\n";
        xml += "    <published>" + published + "</published>\n";
        xml += "    <updated>" + (page.updated.valid ? dateISO(page.updated) : published) + "</updated>\n";
        if (!config_.author.empty())
            xml += "    <author><name>" + xmlEscape(config_.author) + "</name></author>\n";
        for (const auto& tag : page.tags)
            xml += "    <category term=\"" + xmlEscape(tag) + "\"/>\n";
        if (!page.excerpt.empty())
            xml += "    <summary type=\"text\">" + xmlEscape(page.excerpt) + "</summary>\n";
        xml += "    <content type=\"html\">" + xmlEscape(page.html) + "</content>\n";
        xml += "  </entry>\n";
    }
    xml += "</feed>\n";
    writeUrl("/" + config_.feedPath, xml);
}

void Site::buildSitemap() {
    if (!config_.sitemap) return;
    std::string xml = "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n";
    xml += "<urlset xmlns=\"http://www.sitemaps.org/schemas/sitemap/0.9\">\n";
    std::set<std::string> seen;
    for (const auto& entry : writtenUrls_) {
        if (!seen.insert(entry.first).second) continue;
        xml += "  <url>\n    <loc>" + xmlEscape(config_.absolute(entry.first)) + "</loc>\n";
        if (!entry.second.empty()) xml += "    <lastmod>" + xmlEscape(entry.second) + "</lastmod>\n";
        xml += "  </url>\n";
    }
    xml += "</urlset>\n";
    writeUrl("/" + config_.sitemapPath, xml);
}

void Site::buildRobots() {
    if (!config_.robots) return;
    std::string text = "User-agent: *\nAllow: /\n";
    if (config_.sitemap) text += "\nSitemap: " + config_.absolute("/" + config_.sitemapPath) + "\n";
    writeUrl("/robots.txt", text);
}

void Site::copyStatic() {
    const fs::path staticDir = root_ / toPath(config_.staticDir);
    if (!isDirectory(staticDir)) return;
    for (const auto& file : listFilesRecursive(staticDir)) {
        const fs::path rel = fs::relative(file, staticDir);
        const fs::path dest = outputDir_ / rel;
        const std::string data = readFile(file);
        if (writeFileIfChanged(dest, data)) ++stats_.outputs;
        ++stats_.assets;
    }
}

void Site::checkInternalLinks() {
    std::set<std::string> reported;
    const std::vector<fs::path> files = listFilesRecursive(outputDir_);
    for (const auto& file : files) {
        const std::string ext = toLower(toUtf8(file.extension()));
        if (ext != ".html" && ext != ".htm") continue;
        const std::string html = readFile(file);
        const std::string rel = toUtf8(fs::relative(file, outputDir_));

        for (const char* attr : {"href=\"", "src=\""}) {
            size_t pos = 0;
            while ((pos = html.find(attr, pos)) != std::string::npos) {
                pos += std::strlen(attr);
                const size_t end = html.find('"', pos);
                if (end == std::string::npos) break;
                std::string url = html.substr(pos, end - pos);
                pos = end + 1;
                if (url.empty() || url[0] == '#' || url[0] != '/') continue;
                if (startsWith(url, "//")) continue;
                const size_t cut = url.find_first_of("?#");
                if (cut != std::string::npos) url = url.substr(0, cut);
                if (url.empty()) continue;
                const fs::path target = outputPathFor(url);
                if (isRegularFile(target)) continue;
                if (!reported.insert(url).second) continue;
                ++stats_.brokenLinks;
                warn("broken internal link in " + rel + ": " + url);
                if (stats_.brokenLinks >= 25) {
                    warn("stopped after 25 broken links");
                    return;
                }
            }
        }
    }
}

bool Site::build(std::string& error) {
    const std::int64_t started = nowMillis();
    buildDate_ = nowISO();
    buildDay_ = buildDate_.substr(0, 10);
    writtenUrls_.clear();

    if (config_.cleanOutput) removeTree(outputDir_);
    ensureDir(outputDir_);

    // The chosen style and pattern are compiled into a stylesheet beside the pages.
    if (writeFileIfChanged(outputDir_ /
                               "theme.css",
                           themeCss(styleId_, patternId_, paperMarginId_, paperGrid_))) {
        ++stats_.outputs;
    }
    ++stats_.assets;

    if (config_.palettesJs) {
        if (writeFileIfChanged(outputDir_ / "palettes.js", palettesJs())) ++stats_.outputs;
        ++stats_.assets;
    }

    buildPages();  // also prepares the shared template bindings
    buildSectionListings();
    buildTagPages();
    if (templates_.has("404.html")) {
        Page notFound;
        notFound.generated = true;
        notFound.title = "Not Found";
        notFound.url = "/404.html";
        notFound.templateName = "404.html";
        Value ctx = Value::object();
        ctx.set("page", pageValue(notFound));
        const std::vector<const Value*> bindings{&ctx, &baseBindings_};
        renderPage(notFound, bindings, "404.html");
    }
    buildFeed();
    buildSitemap();
    buildRobots();
    copyStatic();
    if (options_.checkLinks) checkInternalLinks();

    stats_.seconds = static_cast<double>(nowMillis() - started) / 1000.0;
    error.clear();
    return true;
}

}  // namespace sg
