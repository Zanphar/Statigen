#include "draw.hpp"

#include <windows.h>
#include <gdiplus.h>

namespace sg::ui {
namespace {

using namespace Gdiplus;

void addRoundedPath(GraphicsPath& path, const RectF& r, float radius) {
    const float d = radius * 2.0f;
    if (radius <= 0.5f || r.Width <= d + 1.0f || r.Height <= d + 1.0f) {
        path.AddRectangle(r);
        return;
    }
    path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    path.AddArc(r.GetRight() - d, r.Y, d, d, 270.0f, 90.0f);
    path.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0.0f, 90.0f);
    path.AddArc(r.X, r.GetBottom() - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

StringAlignment toAlignment(Align align) {
    switch (align) {
        case Align::Center: return StringAlignmentCenter;
        case Align::Far: return StringAlignmentFar;
        default: return StringAlignmentNear;
    }
}

}  // namespace

void fillRounded(Graphics& g, const RectF& r, float radius, const Color& color) {
    if (r.Width <= 0.0f || r.Height <= 0.0f) return;
    GraphicsPath path;
    addRoundedPath(path, r, radius);
    SolidBrush brush(color);
    g.FillPath(&brush, &path);
}

void strokeRounded(Graphics& g, const RectF& r, float radius, const Color& color, float width) {
    if (r.Width <= 0.0f || r.Height <= 0.0f) return;
    GraphicsPath path;
    addRoundedPath(path, r, radius);
    Pen pen(color, width);
    g.DrawPath(&pen, &path);
}

void fillBox(Graphics& g, const RectF& r, const Color& color) {
    if (r.Width <= 0.0f || r.Height <= 0.0f) return;
    SolidBrush brush(color);
    g.FillRectangle(&brush, r);
}

void drawRule(Graphics& g, float x1, float y1, float x2, float y2, const Color& color, float width) {
    Pen pen(color, width);
    g.DrawLine(&pen, x1, y1, x2, y2);
}

void drawText(Graphics& g, const std::wstring& text, const Font& font, const RectF& rect,
              const Color& color, Align align, Align valign, bool ellipsis) {
    if (text.empty() || rect.Width <= 0.0f) return;
    StringFormat format;
    format.SetAlignment(toAlignment(align));
    format.SetLineAlignment(toAlignment(valign));
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    if (ellipsis) format.SetTrimming(StringTrimmingEllipsisCharacter);
    SolidBrush brush(color);
    g.DrawString(text.c_str(), (INT)text.size(), &font, rect, &format, &brush);
}

void drawGlyph(Graphics& g, wchar_t glyph, const Font& font, const RectF& rect, const Color& color) {
    const std::wstring text(1, glyph);
    StringFormat format;
    format.SetAlignment(StringAlignmentCenter);
    format.SetLineAlignment(StringAlignmentCenter);
    SolidBrush brush(color);
    g.DrawString(text.c_str(), 1, &font, rect, &format, &brush);
}

RectF measureText(Graphics& g, const std::wstring& text, const Font& font) {
    RectF bounds(0.0f, 0.0f, 0.0f, 0.0f);
    if (text.empty()) return bounds;
    StringFormat format;
    format.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsMeasureTrailingSpaces);
    g.MeasureString(text.c_str(), (INT)text.size(), &font, PointF(0.0f, 0.0f), &format, &bounds);
    return bounds;
}

std::wstring widen(const std::string& text) {
    if (text.empty()) return std::wstring();
    const int needed = MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), nullptr, 0);
    if (needed <= 0) return std::wstring();
    std::wstring out((size_t)needed, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), out.data(), needed);
    return out;
}

std::string narrow(const std::wstring& text) {
    if (text.empty()) return std::string();
    const int needed = WideCharToMultiByte(CP_UTF8, 0, text.data(), (int)text.size(), nullptr, 0,
                                           nullptr, nullptr);
    if (needed <= 0) return std::string();
    std::string out((size_t)needed, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), (int)text.size(), out.data(), needed, nullptr,
                        nullptr);
    return out;
}

}  // namespace sg::ui
