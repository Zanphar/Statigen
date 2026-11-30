#pragma once

#include <windows.h>
#include <gdiplus.h>

namespace sg::ui {

// Palette for the Studio interface: dark, neutral, high contrast.
struct Theme {
    Gdiplus::Color bg{255, 13, 15, 20};
    Gdiplus::Color header{255, 15, 17, 23};
    Gdiplus::Color sidebar{255, 17, 20, 26};
    Gdiplus::Color card{255, 21, 25, 34};
    Gdiplus::Color input{255, 28, 33, 43};
    Gdiplus::Color border{255, 38, 44, 56};
    Gdiplus::Color borderSoft{255, 30, 36, 47};
    Gdiplus::Color text{255, 231, 234, 240};
    Gdiplus::Color muted{255, 142, 150, 168};
    Gdiplus::Color dim{255, 107, 115, 133};
    Gdiplus::Color accent{255, 79, 124, 255};
    Gdiplus::Color accentHover{255, 106, 144, 255};
    Gdiplus::Color accentPress{255, 63, 103, 226};
    Gdiplus::Color success{255, 74, 222, 128};
    Gdiplus::Color warn{255, 251, 191, 36};
    Gdiplus::Color danger{255, 248, 113, 113};
    Gdiplus::Color consoleBg{255, 10, 12, 17};
};

inline Gdiplus::Color withAlpha(const Gdiplus::Color& c, int alpha) {
    return Gdiplus::Color((BYTE)alpha, c.GetR(), c.GetG(), c.GetB());
}

inline Gdiplus::Color mix(const Gdiplus::Color& a, const Gdiplus::Color& b, float t) {
    auto lerp = [t](BYTE x, BYTE y) { return (BYTE)(x + (y - x) * t); };
    return Gdiplus::Color(a.GetA(), lerp(a.GetR(), b.GetR()), lerp(a.GetG(), b.GetG()), lerp(a.GetB(), b.GetB()));
}

inline COLORREF toColorRef(const Gdiplus::Color& c) {
    return RGB(c.GetR(), c.GetG(), c.GetB());
}

}  // namespace sg::ui
