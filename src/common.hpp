// Statigen - a fast, self-contained static site generator.
// Common string, filesystem and date helpers.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace sg {

namespace fs = std::filesystem;

constexpr const char* kGenerator = "Statigen";
constexpr const char* kVersion = "1.0.0";

// ---------------------------------------------------------------- filesystem
fs::path toPath(const std::string& utf8);
std::string toUtf8(const fs::path& p);

std::string readFile(const fs::path& p);
bool writeFile(const fs::path& p, std::string_view data);       // creates parents
bool writeFileIfChanged(const fs::path& p, std::string_view data);
bool pathExists(const fs::path& p);
bool isDirectory(const fs::path& p);
bool isRegularFile(const fs::path& p);
std::uintmax_t fileSize(const fs::path& p);
std::int64_t fileMtime(const fs::path& p);                      // ns since epoch-ish
void removeTree(const fs::path& p);
void ensureDir(const fs::path& p);
std::vector<fs::path> listFilesRecursive(const fs::path& dir);

// ------------------------------------------------------------------- strings
bool startsWith(std::string_view s, std::string_view prefix);
bool endsWith(std::string_view s, std::string_view suffix);
bool contains(std::string_view s, std::string_view needle);
bool iequals(std::string_view a, std::string_view b);

std::string trim(std::string_view s);
std::string trimLeft(std::string_view s);
std::string trimRight(std::string_view s);
std::string toLower(std::string_view s);
std::string toUpper(std::string_view s);
std::string replaceAll(std::string s, std::string_view from, std::string_view to);
std::vector<std::string> split(std::string_view s, char sep);
std::vector<std::string> splitWhitespace(std::string_view s);
std::vector<std::string> splitLines(std::string_view s);
std::string join(const std::vector<std::string>& parts, std::string_view sep);

std::string htmlEscape(std::string_view s);
std::string xmlEscape(std::string_view s);
std::string urlEncode(std::string_view s);
std::string slugify(std::string_view s);
std::string stripTags(std::string_view html);
std::string decodeEntities(std::string_view text);
std::string minifyHtml(std::string_view html);
// Lays a rendered page out line by line, indented two spaces per block level.
std::string prettyHtml(std::string_view html);
std::string collapseWhitespace(std::string_view s);

// --------------------------------------------------------------------- dates
struct DateTime {
    int year = 1970, month = 1, day = 1;
    int hour = 0, minute = 0, second = 0;
    bool valid = false;
};

DateTime parseDate(std::string_view text);
// Supports strftime patterns (when the pattern contains '%') and the
// token style used by most SSGs: YYYY YY MMMM MMM MM M DD D EEEE EEE HH H mm ss
std::string formatDate(const DateTime& dt, std::string_view format);
std::string dateISO(const DateTime& dt);      // 2026-01-05T09:30:00Z
std::string dateDay(const DateTime& dt);      // 2026-01-05
std::int64_t toUnixSeconds(const DateTime& dt);
std::string nowISO();

// ---------------------------------------------------------------------- misc
std::int64_t nowMillis();
std::string padNumber(int value, int width);

}  // namespace sg
