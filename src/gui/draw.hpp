#pragma once

#include <windows.h>
#include <gdiplus.h>

#include <string>

namespace sg::ui {

enum class Align { Near, Center, Far };

void fillRounded(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float radius,
                 const Gdiplus::Color& color);
void strokeRounded(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float radius,
                   const Gdiplus::Color& color, float width = 1.0f);
void fillBox(Gdiplus::Graphics& g, const Gdiplus::RectF& r, const Gdiplus::Color& color);
void drawRule(Gdiplus::Graphics& g, float x1, float y1, float x2, float y2,
              const Gdiplus::Color& color, float width = 1.0f);

void drawText(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::Font& font,
              const Gdiplus::RectF& rect, const Gdiplus::Color& color,
              Align align = Align::Near, Align valign = Align::Center, bool ellipsis = true);

void drawGlyph(Gdiplus::Graphics& g, wchar_t glyph, const Gdiplus::Font& font,
               const Gdiplus::RectF& rect, const Gdiplus::Color& color);

Gdiplus::RectF measureText(Gdiplus::Graphics& g, const std::wstring& text,
                           const Gdiplus::Font& font);

std::wstring widen(const std::string& text);
std::string narrow(const std::wstring& text);

}  // namespace sg::ui
