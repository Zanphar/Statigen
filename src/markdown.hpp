// Markdown -> HTML renderer (CommonMark flavoured, dependency free).
#pragma once

#include <string>
#include <vector>

namespace sg {

struct MdOptions {
    bool tables = true;
    bool footnotes = true;
    bool smart = true;
    bool emoji = true;
    bool highlight = true;
    bool taskLists = true;
    bool anchors = true;
    bool autolinkBare = true;
    bool hardWrap = false;
};

struct MdHeading {
    int level = 0;
    std::string id;
    std::string text;
    std::string html;
};

struct MdResult {
    std::string html;
    std::string toc;
    std::string plain;
    std::vector<MdHeading> headings;
    int words = 0;
};

MdResult renderMarkdown(const std::string& source, const MdOptions& options = {});

}  // namespace sg
