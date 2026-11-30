// Statigen icon generator - renders the product icon and writes a
// multi-resolution Windows .ico file. Self-contained: no third-party libraries.
//
//   g++ -std=c++20 -O2 -o bin/make-icon tools/make_icon.cpp
//   bin/make-icon assets/statigen.ico
//
// The design is a rounded gradient tile (indigo -> sky) holding a stack of
// pages: the front sheet carries three rounded text bars and a folded corner.
// Everything is drawn procedurally at each size with supersampling, so the
// small frames stay crisp instead of being downscaled from one bitmap.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

struct Rgb {
    float r = 0, g = 0, b = 0;
};

struct Rgba {
    float r = 0, g = 0, b = 0, a = 0;
};

// Source-over compositing in straight (non-premultiplied) alpha.
Rgba over(Rgba dst, Rgb src, float alpha) {
    const float a = std::clamp(alpha, 0.0f, 1.0f);
    if (a <= 0.0f) return dst;
    const float outA = a + dst.a * (1.0f - a);
    if (outA <= 0.0f) return Rgba{};
    Rgba out;
    out.a = outA;
    out.r = (src.r * a + dst.r * dst.a * (1.0f - a)) / outA;
    out.g = (src.g * a + dst.g * dst.a * (1.0f - a)) / outA;
    out.b = (src.b * a + dst.b * dst.a * (1.0f - a)) / outA;
    return out;
}

Rgb gradient(float t) {
    struct Stop {
        float pos;
        Rgb color;
    };
    static const Stop stops[] = {
        {0.00f, { 99.0f, 91.0f, 255.0f}},   // indigo
        {0.55f, { 45.0f, 118.0f, 236.0f}},  // blue
        {1.00f, { 14.0f, 165.0f, 233.0f}},  // sky
    };
    constexpr int count = 3;
    if (t <= stops[0].pos) return stops[0].color;
    for (int i = 1; i < count; ++i) {
        if (t <= stops[i].pos) {
            const float span = stops[i].pos - stops[i - 1].pos;
            float k = span > 0.0f ? (t - stops[i - 1].pos) / span : 0.0f;
            k = k * k * (3.0f - 2.0f * k);
            return {stops[i - 1].color.r + (stops[i].color.r - stops[i - 1].color.r) * k,
                    stops[i - 1].color.g + (stops[i].color.g - stops[i - 1].color.g) * k,
                    stops[i - 1].color.b + (stops[i].color.b - stops[i - 1].color.b) * k};
        }
    }
    return stops[count - 1].color;
}

bool insideRoundRect(float x, float y, float x0, float y0, float x1, float y1, float radius) {
    if (x < x0 || x > x1 || y < y0 || y > y1) return false;
    const float r = std::min(radius, std::min(x1 - x0, y1 - y0) * 0.5f);
    const float cx = std::clamp(x, x0 + r, x1 - r);
    const float cy = std::clamp(y, y0 + r, y1 - r);
    const float dx = x - cx;
    const float dy = y - cy;
    return dx * dx + dy * dy <= r * r;
}

// ------------------------------------------------------------------- geometry
constexpr float kTile0 = 0.03f;
constexpr float kTile1 = 0.97f;
constexpr float kTileRadius = 0.215f;

struct Page {
    float x0, y0, x1, y1, radius, fold;
};

constexpr Page kFront{0.235f, 0.185f, 0.705f, 0.815f, 0.048f, 0.135f};
constexpr float kLayerMid = 0.052f;   // offset of the sheet just behind the front
constexpr float kLayerBack = 0.104f;  // offset of the furthest sheet

struct Bar {
    float x0, y0, x1, y1;
};

// Three text bars on the front sheet; the last one is short, which reads as a
// finished document rather than a generic stack of lines.
constexpr Bar kBars[3] = {
    {0.300f, 0.360f, 0.640f, 0.418f},
    {0.300f, 0.483f, 0.640f, 0.541f},
    {0.300f, 0.606f, 0.478f, 0.664f},
};

bool insideSheet(float x, float y, float dx, float dy) {
    return insideRoundRect(x, y, kFront.x0 + dx, kFront.y0 + dy, kFront.x1 + dx, kFront.y1 + dy,
                           kFront.radius);
}

bool insideFrontSheet(float x, float y) {
    if (!insideSheet(x, y, 0.0f, 0.0f)) return false;
    // Cut the top-right corner away so the page reads as a document.
    const float u = x - (kFront.x1 - kFront.fold);
    const float v = (kFront.y0 + kFront.fold) - y;
    if (u > 0.0f && v > 0.0f && u + v > kFront.fold) return false;
    return true;
}

bool insideFold(float x, float y) {
    const float u = x - (kFront.x1 - kFront.fold);
    const float v = y - kFront.y0;
    return u >= 0.0f && v >= 0.0f && u + v <= kFront.fold;
}

// --------------------------------------------------------------------- shading
Rgba samplePoint(float x, float y, float px) {
    Rgba c;
    if (!insideRoundRect(x, y, kTile0, kTile0, kTile1, kTile1, kTileRadius)) return c;

    const Rgb base = gradient(std::clamp((x + y) * 0.5f, 0.0f, 1.0f));
    c = {base.r, base.g, base.b, 1.0f};

    // Soft light from the upper left, so the tile has a little depth.
    const float glowD = std::hypot(x - 0.26f, y - 0.10f);
    const float glow = std::clamp(1.0f - glowD / 0.85f, 0.0f, 1.0f);
    c = over(c, {255.0f, 255.0f, 255.0f}, 0.20f * glow * glow);

    // Dusk towards the bottom edge.
    const float shade = std::clamp((y - 0.55f) / 0.45f, 0.0f, 1.0f);
    c = over(c, {10.0f, 16.0f, 44.0f}, 0.18f * shade * shade);

    // One-pixel inner rim keeps the tile from looking flat on light desktops.
    if (!insideRoundRect(x, y, kTile0 + px, kTile0 + px, kTile1 - px, kTile1 - px,
                         kTileRadius - px)) {
        c = over(c, {255.0f, 255.0f, 255.0f}, 0.16f);
    }

    // Sheets behind the front page: solid, cool tints so they read as a stack
    // rather than a glow. Each sheet further back is a little darker.
    if (insideSheet(x, y, kLayerBack, kLayerBack * 0.69f)) {
        c = over(c, {176.0f, 190.0f, 236.0f}, 1.0f);
    }
    if (insideSheet(x, y, kLayerMid, kLayerMid * 0.69f)) {
        c = over(c, {211.0f, 221.0f, 249.0f}, 1.0f);
    }

    if (insideFrontSheet(x, y)) {
        const float k = std::clamp((y - kFront.y0) / (kFront.y1 - kFront.y0), 0.0f, 1.0f);
        c = over(c, {255.0f - 12.0f * k, 255.0f - 9.0f * k, 255.0f - 3.0f * k}, 1.0f);
    }
    if (insideFold(x, y)) {
        c = over(c, {214.0f, 220.0f, 250.0f}, 1.0f);
    }

    for (const Bar& bar : kBars) {
        if (insideRoundRect(x, y, bar.x0, bar.y0, bar.x1, bar.y1, (bar.y1 - bar.y0) * 0.5f)) {
            c = over(c, {79.0f, 70.0f, 229.0f}, 1.0f);
        }
    }
    return c;
}

// --------------------------------------------------------------------- raster
struct Image {
    int size = 0;
    std::vector<std::uint8_t> pixels;  // BGRA, top-down
};

Image render(int size) {
    const int samples = size <= 32 ? 8 : 4;
    Image image;
    image.size = size;
    image.pixels.assign(static_cast<std::size_t>(size) * size * 4, 0);

    const float px = 1.0f / static_cast<float>(size);
    const float perPixel = static_cast<float>(samples * samples);

    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            float r = 0, g = 0, b = 0, a = 0;
            for (int sy = 0; sy < samples; ++sy) {
                for (int sx = 0; sx < samples; ++sx) {
                    const float fx = (static_cast<float>(x) + (sx + 0.5f) / samples) * px;
                    const float fy = (static_cast<float>(y) + (sy + 0.5f) / samples) * px;
                    const Rgba s = samplePoint(fx, fy, px);
                    r += s.r * s.a;
                    g += s.g * s.a;
                    b += s.b * s.a;
                    a += s.a;
                }
            }
            std::uint8_t* out = &image.pixels[(static_cast<std::size_t>(y) * size + x) * 4];
            const float alpha = a / perPixel;
            if (alpha <= 0.0f) continue;
            // Accumulated premultiplied colour; divide to store straight alpha.
            out[0] = static_cast<std::uint8_t>(std::lround(std::clamp(b / a, 0.0f, 255.0f)));
            out[1] = static_cast<std::uint8_t>(std::lround(std::clamp(g / a, 0.0f, 255.0f)));
            out[2] = static_cast<std::uint8_t>(std::lround(std::clamp(r / a, 0.0f, 255.0f)));
            out[3] = static_cast<std::uint8_t>(std::lround(std::clamp(alpha * 255.0f, 0.0f, 255.0f)));
        }
    }
    return image;
}

// ----------------------------------------------------------------------- .ico
void put16(std::string& out, std::uint16_t value) {
    out.push_back(static_cast<char>(value & 0xFF));
    out.push_back(static_cast<char>((value >> 8) & 0xFF));
}

void put32(std::string& out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) out.push_back(static_cast<char>((value >> (8 * i)) & 0xFF));
}

// A 32-bit bottom-up DIB plus its AND mask, as stored in an icon frame.
std::string imageData(const Image& image) {
    const int width = image.size;
    const int height = image.size;
    const int maskRow = ((width + 31) / 32) * 4;

    std::string data;
    put32(data, 40);                                           // BITMAPINFOHEADER
    put32(data, static_cast<std::uint32_t>(width));
    put32(data, static_cast<std::uint32_t>(height * 2));       // colour + mask
    put16(data, 1);                                            // planes
    put16(data, 32);                                           // bits per pixel
    put32(data, 0);                                            // BI_RGB
    put32(data, static_cast<std::uint32_t>(width * height * 4 + maskRow * height));
    put32(data, 0);
    put32(data, 0);
    put32(data, 0);
    put32(data, 0);

    for (int y = height - 1; y >= 0; --y) {
        const std::uint8_t* row = &image.pixels[static_cast<std::size_t>(y) * width * 4];
        data.append(reinterpret_cast<const char*>(row), static_cast<std::size_t>(width) * 4);
    }
    for (int y = height - 1; y >= 0; --y) {
        std::string mask(static_cast<std::size_t>(maskRow), '\0');
        for (int x = 0; x < width; ++x) {
            const std::uint8_t alpha =
                image.pixels[(static_cast<std::size_t>(y) * width + x) * 4 + 3];
            if (alpha < 128) mask[static_cast<std::size_t>(x) / 8] |= static_cast<char>(0x80u >> (x % 8));
        }
        data += mask;
    }
    return data;
}

}  // namespace

int main(int argc, char** argv) {
    const std::string outPath = argc > 1 ? argv[1] : "assets/statigen.ico";
    const int sizes[] = {16, 24, 32, 48, 64, 128, 256};

    std::vector<Image> images;
    std::vector<std::string> frames;
    for (int size : sizes) {
        images.push_back(render(size));
        frames.push_back(imageData(images.back()));
    }

    std::string file;
    put16(file, 0);                                                 // reserved
    put16(file, 1);                                                 // type: icon
    put16(file, static_cast<std::uint16_t>(frames.size()));

    std::uint32_t offset = 6 + 16 * static_cast<std::uint32_t>(frames.size());
    for (std::size_t i = 0; i < frames.size(); ++i) {
        const int size = images[i].size;
        file.push_back(static_cast<char>(size >= 256 ? 0 : size));  // 0 means 256
        file.push_back(static_cast<char>(size >= 256 ? 0 : size));
        file.push_back(0);                                          // palette size
        file.push_back(0);                                          // reserved
        put16(file, 1);                                             // planes
        put16(file, 32);                                            // bits per pixel
        put32(file, static_cast<std::uint32_t>(frames[i].size()));
        put32(file, offset);
        offset += static_cast<std::uint32_t>(frames[i].size());
    }
    for (const std::string& frame : frames) file += frame;

    std::FILE* out = std::fopen(outPath.c_str(), "wb");
    if (!out) {
        std::fprintf(stderr, "error: cannot write %s\n", outPath.c_str());
        return 1;
    }
    const std::size_t written = std::fwrite(file.data(), 1, file.size(), out);
    std::fclose(out);
    if (written != file.size()) {
        std::fprintf(stderr, "error: short write to %s\n", outPath.c_str());
        return 1;
    }

    std::printf("wrote %s (%zu sizes, %zu bytes)\n", outPath.c_str(), frames.size(), file.size());
    return 0;
}
