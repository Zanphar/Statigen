// Dependency-free syntax highlighting for the languages a blog actually uses.
#pragma once

#include <string>
#include <string_view>

namespace sg {

// Returns HTML with <span class="..."> tokens; always HTML-escapes the source.
std::string highlightCode(std::string_view code, std::string_view language);

// True when a language has a dedicated tokenizer.
bool isHighlightLanguage(std::string_view language);

}  // namespace sg
