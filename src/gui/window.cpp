#include "window.hpp"

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <gdiplus.h>
#include <objbase.h>
#include <richedit.h>
#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "common.hpp"
#include "config.hpp"
#include "draw.hpp"
#include "themes.hpp"

#ifndef MSFTEDIT_CLASS
#define MSFTEDIT_CLASS L"RICHEDIT50W"
#endif

using namespace Gdiplus;
using namespace sg::ui;

namespace sg::gui {
namespace {

constexpr UINT kMsgLog = WM_APP + 1;
constexpr UINT kMsgBuildDone = WM_APP + 2;
constexpr UINT kMsgListening = WM_APP + 3;
constexpr UINT_PTR kTimerTick = 1;
constexpr UINT_PTR kTimerPathChange = 2;
constexpr UINT kPathChangeDelayMs = 700;
constexpr int kPaperGridPresets[] = {16, 24, 32, 48};

const wchar_t* kWindowClass = L"StatigenStudioWindow";

// IDI_STATIGEN in assets/statigen.rc.
constexpr WORD kAppIconId = 101;

// Segoe MDL2 Assets glyphs.
constexpr wchar_t kGlyphBolt = 0xE945;
constexpr wchar_t kGlyphPlay = 0xE768;
constexpr wchar_t kGlyphStop = 0xE71A;
constexpr wchar_t kGlyphAdd = 0xE710;
constexpr wchar_t kGlyphHelp = 0xE897;
constexpr wchar_t kGlyphFolder = 0xE8B7;
constexpr wchar_t kGlyphOpen = 0xE8A7;
constexpr wchar_t kGlyphCopy = 0xE8C8;
constexpr wchar_t kGlyphDelete = 0xE74D;
constexpr wchar_t kGlyphCheck = 0xE73E;
constexpr wchar_t kGlyphChevron = 0xE70D;

const wchar_t* kProjectUrl = L"https://github.com/Zanphar/statigen";
const wchar_t* kCopyrightLine = L"Copyright (c) 2026 Charles McDonald. All rights reserved.";

// The licence shown in the About dialog, matching bin/LICENSE.md. The file's hard
// line breaks are dropped so the pane wraps each paragraph to its own width.
const wchar_t* kLicenceText =
    LR"(Copyright (c) 2026 Charles McDonald. All rights reserved.

Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.

3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote products derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.)";

struct LogPayload {
    LogLevel level;
    std::string text;
};

COLORREF consoleColor(LogLevel level) {
    switch (level) {
        case LogLevel::Ok: return RGB(74, 222, 128);
        case LogLevel::Warn: return RGB(251, 191, 36);
        case LogLevel::Error: return RGB(248, 113, 113);
        case LogLevel::Accent: return RGB(122, 162, 255);
        case LogLevel::Muted: return RGB(124, 135, 158);
        case LogLevel::Info: break;
    }
    return RGB(201, 209, 227);
}

std::wstring fileNameOf(const std::string& path) {
    if (path.empty()) return std::wstring();
    const fs::path p = toPath(path);
    std::wstring name = p.filename().wstring();
    if (name.empty()) name = p.wstring();
    return name;
}

bool pickFolder(HWND owner, const wchar_t* title, std::wstring& out) {
    wchar_t display[MAX_PATH] = L"";
    BROWSEINFOW info{};
    info.hwndOwner = owner;
    info.lpszTitle = title;
    info.pszDisplayName = display;
    info.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_EDITBOX;
    PIDLIST_ABSOLUTE item = SHBrowseForFolderW(&info);
    if (!item) return false;
    wchar_t path[MAX_PATH * 2] = L"";
    const bool ok = SHGetPathFromIDListW(item, path) != FALSE;
    CoTaskMemFree(item);
    if (ok) out.assign(path);
    return ok;
}

void copyToClipboard(HWND owner, const std::wstring& text) {
    if (!OpenClipboard(owner)) return;
    EmptyClipboard();
    const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (memory) {
        void* target = GlobalLock(memory);
        if (target) {
            std::memcpy(target, text.c_str(), bytes);
            GlobalUnlock(memory);
            SetClipboardData(CF_UNICODETEXT, memory);
        } else {
            GlobalFree(memory);
        }
    }
    CloseClipboard();
}

// The real icon is embedded in the executable; the drawn one below is only a
// fallback for builds made without the resource script.
HICON loadAppIcon(int width, int height) {
    const HINSTANCE module = GetModuleHandleW(nullptr);
    if (!module) return nullptr;
    return static_cast<HICON>(LoadImageW(module, MAKEINTRESOURCEW(kAppIconId), IMAGE_ICON, width,
                                        height, LR_DEFAULTCOLOR | LR_SHARED));
}

HICON makeAppIcon(int size) {
    BITMAPV5HEADER header{};
    header.bV5Size = sizeof(header);
    header.bV5Width = size;
    header.bV5Height = -size;
    header.bV5Planes = 1;
    header.bV5BitCount = 32;
    header.bV5Compression = BI_BITFIELDS;
    header.bV5RedMask = 0x00FF0000;
    header.bV5GreenMask = 0x0000FF00;
    header.bV5BlueMask = 0x000000FF;
    header.bV5AlphaMask = 0xFF000000;

    void* bits = nullptr;
    HDC screen = GetDC(nullptr);
    HBITMAP color = CreateDIBSection(screen, reinterpret_cast<BITMAPINFO*>(&header), DIB_RGB_COLORS,
                                    &bits, nullptr, 0);
    ReleaseDC(nullptr, screen);
    if (!color || !bits) {
        if (color) DeleteObject(color);
        return nullptr;
    }

    {
        Bitmap bitmap(size, size, size * 4, PixelFormat32bppPARGB, static_cast<BYTE*>(bits));
        Graphics g(&bitmap);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g.Clear(Color(0, 0, 0, 0));

        GraphicsPath path;
        const float inset = size * 0.06f;
        const RectF tile(inset, inset, size - inset * 2.0f, size - inset * 2.0f);
        const float radius = size * 0.22f;
        const float d = radius * 2.0f;
        path.AddArc(tile.X, tile.Y, d, d, 180.0f, 90.0f);
        path.AddArc(tile.GetRight() - d, tile.Y, d, d, 270.0f, 90.0f);
        path.AddArc(tile.GetRight() - d, tile.GetBottom() - d, d, d, 0.0f, 90.0f);
        path.AddArc(tile.X, tile.GetBottom() - d, d, d, 90.0f, 90.0f);
        path.CloseFigure();
        SolidBrush accent(Color(255, 79, 124, 255));
        g.FillPath(&accent, &path);

        FontFamily family(L"Segoe UI");
        Font letter(&family, size * 0.56f, FontStyleBold, UnitPixel);
        StringFormat format;
        format.SetAlignment(StringAlignmentCenter);
        format.SetLineAlignment(StringAlignmentCenter);
        SolidBrush white(Color(255, 255, 255, 255));
        g.DrawString(L"S", 1, &letter, RectF(0, 0, (float)size, (float)size), &format, &white);
    }

    HBITMAP mask = CreateBitmap(size, size, 1, 1, nullptr);
    ICONINFO iconInfo{};
    iconInfo.fIcon = TRUE;
    iconInfo.hbmColor = color;
    iconInfo.hbmMask = mask;
    HICON icon = CreateIconIndirect(&iconInfo);
    DeleteObject(color);
    if (mask) DeleteObject(mask);
    return icon;
}

}  // namespace

using namespace Gdiplus;

Window::Window(HINSTANCE instance) : instance_(instance) {
    settings_ = loadSettings();
    icon_ = makeAppIcon(32);

    // Header mark: the embedded icon at a size that stays sharp once scaled.
    if (HICON logo = loadAppIcon(128, 128)) {
        logoBitmap_.reset(Bitmap::FromHICON(logo));
    }
}

Window::~Window() {
    controller_.stopServe();
    if (buildThread_.joinable()) buildThread_.join();
    if (uiFont_) DeleteObject(uiFont_);
    if (monoFont_) DeleteObject(monoFont_);
    if (inputBrush_) DeleteObject(inputBrush_);
    // Fonts reference the families, so destroy them first.
    fLogo_.reset();
    fTitle_.reset();
    fSubtitle_.reset();
    fSection_.reset();
    fBody_.reset();
    fBodyStrong_.reset();
    fSmall_.reset();
    fButton_.reset();
    fIcon_.reset();
    fIconSmall_.reset();
    fModalTitle_.reset();
    delete uiFamily_;
    delete iconFamily_;
    if (richEditLib_) FreeLibrary(richEditLib_);
}

LRESULT CALLBACK Window::dispatch(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    Window* self = nullptr;
    if (message == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<Window*>(create->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        if (self) self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->handle(message, wParam, lParam);
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

bool Window::create(int showCommand) {
    HDC screen = GetDC(nullptr);
    if (screen) {
        const int dpi = GetDeviceCaps(screen, LOGPIXELSX);
        if (dpi > 0) scale_ = dpi / 96.0f;
        ReleaseDC(nullptr, screen);
    }

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.style = CS_HREDRAW | CS_VREDRAW;
    windowClass.lpfnWndProc = &Window::dispatch;
    windowClass.hInstance = instance_;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (HICON large = loadAppIcon(GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON))) {
        windowClass.hIcon = large;
    } else {
        windowClass.hIcon = icon_;
    }
    if (HICON small = loadAppIcon(GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON))) {
        windowClass.hIconSm = small;
    } else {
        windowClass.hIconSm = icon_;
    }
    windowClass.lpszClassName = kWindowClass;
    RegisterClassExW(&windowClass);

    RECT frame{0, 0, (LONG)S(1220), (LONG)S(900)};
    AdjustWindowRectEx(&frame, WS_OVERLAPPEDWINDOW, FALSE, 0);
    const int width = frame.right - frame.left;
    const int height = frame.bottom - frame.top;

    hwnd_ = CreateWindowExW(0, kWindowClass, L"Statigen Studio",
                            WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT,
                            width, height, nullptr, nullptr, instance_, this);
    if (!hwnd_) return false;

    BOOL dark = TRUE;
    if (HMODULE dwm = LoadLibraryW(L"dwmapi.dll")) {
        using SetAttributeFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
        FARPROC procedure = GetProcAddress(dwm, "DwmSetWindowAttribute");
        SetAttributeFn setAttribute = nullptr;
        static_assert(sizeof(setAttribute) == sizeof(procedure), "function pointer size");
        std::memcpy(&setAttribute, &procedure, sizeof(procedure));
        if (setAttribute) setAttribute(hwnd_, 20, &dark, sizeof(dark));
        FreeLibrary(dwm);
    }

    RECT work{};
    if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0)) {
        RECT current{};
        GetWindowRect(hwnd_, &current);
        const int windowWidth = current.right - current.left;
        const int windowHeight = current.bottom - current.top;
        const int x = work.left + ((work.right - work.left) - windowWidth) / 2;
        const int y = work.top + ((work.bottom - work.top) - windowHeight) / 2;
        SetWindowPos(hwnd_, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    }

    createFonts();
    createChildren();
    applySettings();
    ready_ = true;
    layout();
    refreshTitle();

    ShowWindow(hwnd_, showCommand);
    UpdateWindow(hwnd_);
    SetFocus(editSource_);

    appendLog(LogLevel::Accent, std::string("Statigen Studio ") + kVersion);
    appendLog(LogLevel::Muted, "Native front end for the Statigen static site generator.");
    if (sourceAvailable()) {
        appendLog(LogLevel::Muted, "Site: " + activeSource());
        appendLog(LogLevel::Muted, "Press Ctrl+B to build, or start the dev server on the left.");
    } else {
        appendLog(LogLevel::Muted, "Choose a site folder to begin. Use \"New site\" to create one.");
    }

    SetTimer(hwnd_, kTimerTick, 400, nullptr);
    return true;
}

void Window::createFonts() {
    uiFamily_ = new FontFamily(L"Segoe UI");
    if (!uiFamily_->IsAvailable()) {
        delete uiFamily_;
        uiFamily_ = new FontFamily(L"Tahoma");
    }
    iconFamily_ = new FontFamily(L"Segoe MDL2 Assets");

    fLogo_ = std::make_unique<Font>(uiFamily_, S(17), FontStyleBold, UnitPixel);
    fTitle_ = std::make_unique<Font>(uiFamily_, S(15), FontStyleBold, UnitPixel);
    fSubtitle_ = std::make_unique<Font>(uiFamily_, S(10.5f), FontStyleRegular, UnitPixel);
    fSection_ = std::make_unique<Font>(uiFamily_, S(9.5f), FontStyleBold, UnitPixel);
    fBody_ = std::make_unique<Font>(uiFamily_, S(12), FontStyleRegular, UnitPixel);
    fBodyStrong_ = std::make_unique<Font>(uiFamily_, S(12), FontStyleBold, UnitPixel);
    fSmall_ = std::make_unique<Font>(uiFamily_, S(10.5f), FontStyleRegular, UnitPixel);
    fButton_ = std::make_unique<Font>(uiFamily_, S(11.5f), FontStyleBold, UnitPixel);
    fIcon_ = std::make_unique<Font>(iconFamily_, S(14), FontStyleRegular, UnitPixel);
    fIconSmall_ = std::make_unique<Font>(iconFamily_, S(11), FontStyleRegular, UnitPixel);
    fModalTitle_ = std::make_unique<Font>(uiFamily_, S(17), FontStyleBold, UnitPixel);
}

void Window::createChildren() {
    uiFont_ = CreateFontW(-(int)std::lround(S(15)), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                          DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                          DEFAULT_PITCH, L"Segoe UI");
    monoFont_ = CreateFontW(-(int)std::lround(S(14)), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                            FIXED_PITCH, L"Consolas");
    inputBrush_ = CreateSolidBrush(toColorRef(theme_.input));

    auto makeEdit = [this](int id, DWORD extraStyle) -> HWND {
        HWND edit = CreateWindowExW(0, L"EDIT", L"",
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | extraStyle,
                                    0, 0, 10,
                                    10, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                    instance_, nullptr);
        if (edit) {
            SendMessageW(edit, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont_), TRUE);
            SendMessageW(edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN,
                         MAKELONG((int)S(2), (int)S(2)));
        }
        return edit;
    };

    editSource_ = makeEdit(IdSource, 0);
    editOutput_ = makeEdit(IdOutput, 0);
    editCopyright_ = makeEdit(IdCopyright, 0);
    editPort_ = makeEdit(IdPort, ES_NUMBER);
    editHost_ = makeEdit(IdHost, 0);
    editNewSite_ = makeEdit(0, 0);
    if (editNewSite_) ShowWindow(editNewSite_, SW_HIDE);

    richEditLib_ = LoadLibraryW(L"Msftedit.dll");
    console_ = CreateWindowExW(0, MSFTEDIT_CLASS, L"",
                               WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL |
                                   ES_NOHIDESEL | ES_READONLY,
                               0, 0, 10, 10, hwnd_, nullptr, instance_, nullptr);
    if (console_) {
        SendMessageW(console_, WM_SETFONT, reinterpret_cast<WPARAM>(monoFont_), TRUE);
        SendMessageW(console_, EM_SETBKGNDCOLOR, 0, (LPARAM)toColorRef(theme_.consoleBg));

        CHARFORMAT2W format{};
        format.cbSize = sizeof(format);
        format.dwMask = CFM_COLOR | CFM_FACE | CFM_SIZE;
        format.crTextColor = RGB(201, 209, 227);
        format.yHeight = (LONG)std::lround(10.5 * scale_ * 20.0);
        lstrcpynW(format.szFaceName, L"Consolas", 32);
        SendMessageW(console_, EM_SETCHARFORMAT, SCF_ALL, reinterpret_cast<LPARAM>(&format));
        SendMessageW(console_, EM_SETCHARFORMAT, SCF_DEFAULT, reinterpret_cast<LPARAM>(&format));
    }

    // The About dialog's licence pane: read only, wrapping, with its own scrollbar.
    editLicence_ = CreateWindowExW(0, MSFTEDIT_CLASS, L"",
                                   WS_CHILD | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL |
                                       ES_READONLY | ES_NOHIDESEL,
                                   0, 0, 10, 10, hwnd_, nullptr, instance_, nullptr);
    if (editLicence_) {
        SendMessageW(editLicence_, EM_SETBKGNDCOLOR, 0, (LPARAM)toColorRef(theme_.input));
        CHARFORMAT2W format{};
        format.cbSize = sizeof(format);
        format.dwMask = CFM_COLOR | CFM_FACE | CFM_SIZE;
        format.crTextColor = toColorRef(theme_.muted);
        format.yHeight = (LONG)std::lround(11.5 * scale_ * 20.0);
        lstrcpynW(format.szFaceName, L"Segoe UI", 32);
        SendMessageW(editLicence_, EM_SETCHARFORMAT, SCF_ALL, reinterpret_cast<LPARAM>(&format));
        SendMessageW(editLicence_, EM_SETCHARFORMAT, SCF_DEFAULT, reinterpret_cast<LPARAM>(&format));
        SetWindowTextW(editLicence_, kLicenceText);
        SendMessageW(editLicence_, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN,
                     MAKELPARAM((int)S(6), (int)S(6)));
        ShowWindow(editLicence_, SW_HIDE);
    }
}

void Window::applySettings() {
    std::string source = settings_.options.source;
    if (source.empty() || !siteLooksValid(source)) {
        std::string fallback;
        if (siteLooksValid(toUtf8(fs::current_path()))) {
            fallback = toUtf8(fs::current_path());
        } else {
            for (const auto& recent : settings_.recents) {
                if (siteLooksValid(recent)) {
                    fallback = recent;
                    break;
                }
            }
        }
        if (!fallback.empty()) source = fallback;
        else if (source.empty()) source = toUtf8(fs::current_path());
    }
    settings_.options.source = source;

    setFieldText(editSource_, source);
    setFieldText(editOutput_, settings_.options.outputOverride);
    setFieldText(editPort_, std::to_string(settings_.options.port));
    setFieldText(editHost_, settings_.options.host);

    std::string siteMargin;
    int siteGrid = 24;
    if (siteLooksValid(source)) {
        Config config;
        std::string error;
        if (loadConfig(source, config, error)) {
            siteTitle_ = config.title;
            // An explicit choice in Studio wins over the site's own configuration.
            styleId_ = settings_.options.style.empty() ? config.style : settings_.options.style;
            patternId_ =
                settings_.options.pattern.empty() ? config.pattern : settings_.options.pattern;
            siteMargin = config.paperMargin;
            siteGrid = config.paperGrid;
        }
    }
    if (!isKnownStyle(styleId_)) styleId_ = "default";
    if (!isKnownPattern(patternId_)) patternId_ = "none";
    paperMarginId_ =
        settings_.options.paperMargin.empty() ? siteMargin : settings_.options.paperMargin;
    if (paperMarginId_ != "red") paperMarginId_ = "accent";
    paperGridValue_ = settings_.options.paperGrid >= 8 && settings_.options.paperGrid <= 64
                          ? settings_.options.paperGrid
                          : siteGrid;
    if (paperGridValue_ < 8 || paperGridValue_ > 64) paperGridValue_ = 24;
    loadCopyrightField(source);

    std::wstring newSite = fileNameOf(source).empty() ? L"my-site" : L"my-site";
    const fs::path base = source.empty() ? fs::current_path() : toPath(source).parent_path();
    setFieldText(editNewSite_, toUtf8(base / newSite));
}

void Window::loadCopyrightField(const std::string& source) {
    loadedCopyright_.clear();
    copyrightSource_ = source;
    if (!editCopyright_) return;
    if (!source.empty() && siteLooksValid(source)) {
        std::string value;
        std::string error;
        bool present = false;
        if (loadCopyrightSetting(source, value, present, error) && present) {
            loadedCopyright_ = value;
        }
    }
    setFieldText(editCopyright_, loadedCopyright_);
}

void Window::saveCopyright() {
    if (!editCopyright_) return;
    const std::string source = activeSource();
    if (source.empty() || !siteLooksValid(source)) return;
    // The copyright field still shows the previous site, so reload instead of
    // writing one site's footer into another.
    if (source != copyrightSource_) {
        loadCopyrightField(source);
        return;
    }
    const std::string value = narrow(fieldText(editCopyright_));
    if (value == loadedCopyright_) return;

    std::string error;
    if (!saveCopyrightSetting(source, value, error)) {
        appendLog(LogLevel::Error, error);
        return;
    }
    loadedCopyright_ = value;
    appendLog(LogLevel::Muted, "Saved the footer copyright to statigen.toml.");
}

void Window::layout() {
    if (!hwnd_ || !ready_) return;
    RECT client{};
    GetClientRect(hwnd_, &client);
    const float W = (float)client.right;
    const float H = (float)client.bottom;
    if (W < 10.0f || H < 10.0f) return;

    const float headerH = S(68);
    const float statusH = S(52);
    const float sidebarW = S(348);

    rcHeader_ = RectF(0, 0, W, headerH);
    rcStatusBar_ = RectF(0, H - statusH, W, statusH);
    rcSidebar_ = RectF(0, headerH, sidebarW, H - headerH - statusH);
    rcConsolePanel_ = RectF(sidebarW + S(18), headerH + S(18), W - sidebarW - S(36),
                            H - headerH - statusH - S(36));

    float right = W - S(20);
    versionChip_ = RectF(right - S(58), S(24), S(58), S(21));
    right -= S(58) + S(10);
    btnHelp_ = RectF(right - S(34), S(18), S(34), S(32));
    right -= S(34) + S(8);
    btnNewSite_ = RectF(right - S(112), S(18), S(112), S(32));

    const float chipW = S(176);
    const float marginW = S(128);
    // The margin switch sits against the pattern picker: it changes what the
    // paper pattern draws.
    marginChip_ = RectF(btnNewSite_.X - S(12) - marginW, S(18), marginW, S(32));
    patternChip_ = RectF(marginChip_.X - S(8) - chipW, S(18), chipW, S(32));
    styleChip_ = RectF(patternChip_.X - S(8) - chipW, S(18), chipW, S(32));
    if (styleChip_.X < S(440)) {
        // Too narrow to sit between the title and the header buttons.
        styleChip_ = RectF(0, 0, 0, 0);
        patternChip_ = RectF(0, 0, 0, 0);
        marginChip_ = RectF(0, 0, 0, 0);
    }

    const size_t recentCount = std::min<size_t>(settings_.recents.size(), 2);
    const float pad = S(14);
    const float gap = S(10);
    const float labelH = S(13);
    const float x = S(18);
    const float w = sidebarW - S(36);
    float y = headerH + S(18);

    const float card1 = pad + labelH + S(8) + S(38) +
                        (recentCount > 0 ? S(6) + recentCount * S(26) : 0.0f) + S(12) + labelH +
                        S(6) + S(34) + S(5) + S(13) + pad;
    cardWorkspace_ = RectF(x, y, w, card1);
    y += card1 + gap;

    const float card2 = pad + labelH + S(10) + 3 * S(28) + S(10) + labelH + S(6) + S(26) +
                        S(12) + S(38) + S(6) + S(13) + S(12) + S(40) + pad;
    cardBuild_ = RectF(x, y, w, card2);
    y += card2 + gap;

    const float card3 =
        pad + labelH + S(10) + S(38) + S(10) + S(26) + S(12) + S(36) + S(10) + S(18) + pad;
    cardServe_ = RectF(x, y, w, card3);

    const float ix = x + pad;
    const float iw = w - 2 * pad;

    float iy = cardWorkspace_.Y + pad + labelH + S(8);
    sourceField_ = RectF(ix, iy, iw, S(38));
    for (int i = 0; i < 2; ++i) {
        if (i < (int)recentCount) {
            recentRects_[i] = RectF(ix, sourceField_.GetBottom() + S(6) + i * S(26), iw, S(26));
        } else {
            recentRects_[i] = RectF(0, 0, 0, 0);
        }
    }
    float copyrightY = sourceField_.GetBottom();
    if (recentCount > 0) copyrightY += S(6) + recentCount * S(26);
    copyrightY += S(12);
    copyrightField_ = RectF(ix, copyrightY + labelH + S(6), iw, S(34));
    copyrightHint_ = RectF(ix, copyrightField_.GetBottom() + S(5), iw, S(13));


    iy = cardBuild_.Y + pad + labelH + S(10);
    optDrafts_ = RectF(ix, iy, iw, S(28));
    iy += S(28);
    optMinify_ = RectF(ix, iy, iw, S(28));
    iy += S(28);
    optLinks_ = RectF(ix, iy, iw, S(28));
    iy += S(28) + S(10);
    gridLabel_ = RectF(ix, iy, iw, labelH);
    iy += labelH + S(6);
    gridTrack_ = RectF(ix, iy, iw, S(26));
    iy += S(26) + S(12);
    outputField_ = RectF(ix, iy, iw, S(38));
    iy = outputField_.GetBottom() + S(6);
    outputHint_ = RectF(ix, iy, iw, S(13));
    iy += S(13) + S(12);
    buildButton_ = RectF(ix, iy, iw, S(40));

    iy = cardServe_.Y + pad + labelH + S(10);
    portField_ = RectF(ix, iy, S(86), S(38));
    hostField_ = RectF(ix + S(86) + S(8), iy, iw - S(86) - S(8), S(38));
    iy += S(38) + S(10);
    optWatch_ = RectF(ix, iy, iw, S(26));
    iy += S(26) + S(12);
    const float half = (iw - S(8)) * 0.58f;
    serveButton_ = RectF(ix, iy, half, S(36));
    openButton_ = RectF(ix + half + S(8), iy, iw - half - S(8), S(36));
    iy += S(36) + S(10);
    serveStatus_ = RectF(ix, iy, iw, S(18));

    consoleToolbar_ = RectF(rcConsolePanel_.X, rcConsolePanel_.Y, rcConsolePanel_.Width, S(46));
    consoleChip_ = RectF(rcConsolePanel_.X + S(82), rcConsolePanel_.Y + S(12), S(96), S(22));
    float bx = rcConsolePanel_.GetRight() - S(14);
    openFolderButton_ = RectF(bx - S(112), rcConsolePanel_.Y + S(11), S(112), S(27));
    bx -= S(112) + S(6);
    copyButton_ = RectF(bx - S(64), rcConsolePanel_.Y + S(11), S(64), S(27));
    bx -= S(64) + S(6);
    clearButton_ = RectF(bx - S(64), rcConsolePanel_.Y + S(11), S(64), S(27));

    consoleEditRect_ = RectF(rcConsolePanel_.X + S(1), consoleToolbar_.GetBottom(),
                             rcConsolePanel_.Width - S(2),
                             rcConsolePanel_.GetBottom() - consoleToolbar_.GetBottom() - S(1));

    const float modalWidth = std::min(W - S(80), S(640));
    if (modal_ == Modal::NewSite) {
        const float modalHeight = S(268);
        modalPanel_ = RectF((W - modalWidth) / 2, (H - modalHeight) / 2, modalWidth, modalHeight);
        const float mp = S(24);
        modalField_ = RectF(modalPanel_.X + mp, modalPanel_.Y + S(104),
                            modalPanel_.Width - 2 * mp, S(40));
        modalHint_ = RectF(modalPanel_.X + mp, modalPanel_.Y + S(154),
                           modalPanel_.Width - 2 * mp, S(32));
        modalPrimary_ = RectF(modalPanel_.GetRight() - mp - S(112),
                              modalPanel_.GetBottom() - mp - S(38), S(112), S(38));
        modalSecondary_ = RectF(modalPrimary_.X - S(10) - S(92),
                                modalPanel_.GetBottom() - mp - S(38), S(92), S(38));
        modalTertiary_ = RectF(0, 0, 0, 0);
        modalClose_ = RectF(0, 0, 0, 0);
    } else if (modal_ == Modal::About) {
        const float modalHeight = S(804);
        modalPanel_ = RectF((W - modalWidth) / 2, (H - modalHeight) / 2, modalWidth, modalHeight);
        const float mp = S(26);
        licenceBox_ = RectF(modalPanel_.X + mp, modalPanel_.Y + S(502),
                            modalPanel_.Width - 2 * mp, S(216));
        modalPrimary_ = RectF(modalPanel_.GetRight() - mp - S(96),
                              modalPanel_.GetBottom() - mp - S(38), S(96), S(38));
        modalSecondary_ = RectF(modalPrimary_.X - S(10) - S(164),
                                modalPanel_.GetBottom() - mp - S(38), S(164), S(38));
        modalTertiary_ = RectF(0, 0, 0, 0);
        modalClose_ = RectF(0, 0, 0, 0);
    }

    if (editLicence_) {
        const bool about = modal_ == Modal::About;
        ShowWindow(editLicence_, about ? SW_SHOW : SW_HIDE);
        if (about) {
            MoveWindow(editLicence_, (int)(licenceBox_.X + S(8)), (int)(licenceBox_.Y + S(8)),
                       (int)(licenceBox_.Width - S(16)), (int)(licenceBox_.Height - S(16)), TRUE);
        }
    }

    if (editSource_) {
        MoveWindow(editSource_, (int)(sourceField_.X + S(10)), (int)(sourceField_.Y + S(9)),
                   (int)(sourceField_.Width - S(44)), (int)S(20), TRUE);
    }
    if (editOutput_) {
        MoveWindow(editOutput_, (int)(outputField_.X + S(10)), (int)(outputField_.Y + S(9)),
                   (int)(outputField_.Width - S(20)), (int)S(20), TRUE);
    }
    if (editCopyright_) {
        MoveWindow(editCopyright_, (int)(copyrightField_.X + S(10)),
                   (int)(copyrightField_.Y + S(7)), (int)(copyrightField_.Width - S(20)),
                   (int)S(20), TRUE);
    }
    if (editPort_) {
        MoveWindow(editPort_, (int)(portField_.X + S(10)), (int)(portField_.Y + S(9)),
                   (int)(portField_.Width - S(20)), (int)S(20), TRUE);
    }
    if (editHost_) {
        MoveWindow(editHost_, (int)(hostField_.X + S(10)), (int)(hostField_.Y + S(9)),
                   (int)(hostField_.Width - S(20)), (int)S(20), TRUE);
    }
    if (editNewSite_ && modal_ == Modal::NewSite) {
        MoveWindow(editNewSite_, (int)(modalField_.X + S(12)), (int)(modalField_.Y + S(10)),
                   (int)(modalField_.Width - S(24)), (int)S(20), TRUE);
    }
    if (console_) {
        MoveWindow(console_, (int)consoleEditRect_.X, (int)consoleEditRect_.Y,
                   (int)consoleEditRect_.Width, (int)consoleEditRect_.Height, TRUE);
        const int radius = (int)S(11);
        HRGN region = CreateRoundRectRgn(0, 0, (int)consoleEditRect_.Width + 1,
                                         (int)consoleEditRect_.Height + 1, radius, radius);
        if (region) SetWindowRgn(console_, region, TRUE);
        RECT format{(LONG)S(14), (LONG)S(10), (LONG)(consoleEditRect_.Width - S(14)),
                    (LONG)(consoleEditRect_.Height - S(10))};
        SendMessageW(console_, EM_SETRECT, 0, reinterpret_cast<LPARAM>(&format));
    }
}

void Window::paint(HDC target) {
    if (!ready_) return;
    RECT client{};
    GetClientRect(hwnd_, &client);
    const int width = client.right;
    const int height = client.bottom;
    if (width <= 0 || height <= 0) return;

    Bitmap buffer(width, height, PixelFormat32bppPARGB);
    Graphics g(&buffer);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.Clear(theme_.bg);

    hits_.clear();
    paintHeader(g);
    paintSidebar(g);
    paintConsole(g);
    paintStatusBar(g);
    if (modal_ != Modal::None) paintModal(g);

    Graphics screen(target);
    screen.DrawImage(&buffer, 0, 0, width, height);
}

void Window::addHit(int id, const RectF& rect, bool enabled) {
    if (!enabled || rect.Width <= 0.0f || rect.Height <= 0.0f) return;
    hits_.emplace_back(id, rect);
}

int Window::hitTest(POINT point) const {
    const float px = (float)point.x;
    const float py = (float)point.y;
    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
        const RectF& rect = it->second;
        if (px >= rect.X && px <= rect.X + rect.Width && py >= rect.Y && py <= rect.Y + rect.Height) {
            return it->first;
        }
    }
    return IdNone;
}

void Window::drawCard(Graphics& g, const RectF& rect) {
    fillRounded(g, rect, S(12), theme_.card);
    strokeRounded(g, rect, S(12), theme_.borderSoft);
}

void Window::drawSectionLabel(Graphics& g, float x, float y, float width, const wchar_t* label) {
    drawText(g, label, *fSection_, RectF(x, y, width, S(13)), theme_.dim, Align::Near, Align::Center,
             false);
}

void Window::drawField(Graphics& g, const RectF& rect, bool focused) {
    fillRounded(g, rect, S(8), theme_.input);
    strokeRounded(g, rect, S(8), focused ? withAlpha(theme_.accent, 190) : theme_.border);
}

void Window::drawCheckRow(Graphics& g, int id, const RectF& rect, const wchar_t* label,
                          bool checked) {
    const bool hovered = hoverId_ == id;
    const float boxSize = S(16);
    const RectF box(rect.X, rect.Y + (rect.Height - boxSize) / 2, boxSize, boxSize);
    fillRounded(g, box, S(4), checked ? theme_.accent : theme_.input);
    strokeRounded(g, box, S(4),
                  checked ? theme_.accent : (hovered ? theme_.border : theme_.borderSoft));
    if (checked) {
        drawGlyph(g, kGlyphCheck, *fIconSmall_, box, Color(255, 255, 255, 255));
    }
    drawText(g, label, *fBody_, RectF(rect.X + boxSize + S(10), rect.Y,
                                      rect.Width - boxSize - S(10), rect.Height),
             hovered ? theme_.text : Color(255, 208, 214, 228), Align::Near, Align::Center);
    addHit(id, rect);
}

void Window::drawButton(Graphics& g, int id, const RectF& rect, const wchar_t* label, wchar_t icon,
                        bool primary, bool enabled) {
    const bool hovered = enabled && hoverId_ == id;
    const bool pressed = hovered && pressedId_ == id;

    Color fill;
    Color border;
    Color textColor;
    if (primary) {
        fill = pressed ? theme_.accentPress : (hovered ? theme_.accentHover : theme_.accent);
        if (!enabled) fill = withAlpha(theme_.accent, 60);
        border = Color(0, 0, 0, 0);
        textColor = enabled ? Color(255, 255, 255, 255) : Color(160, 255, 255, 255);
    } else {
        fill = pressed ? Color(255, 30, 36, 48) : (hovered ? Color(255, 33, 39, 52) : Color(255, 26, 31, 41));
        border = hovered ? theme_.border : theme_.borderSoft;
        textColor = enabled ? theme_.text : theme_.dim;
    }

    fillRounded(g, rect, S(8), fill);
    if (!primary) strokeRounded(g, rect, S(8), border);

    const bool compact = rect.Height < S(32);
    const Font& font = compact ? *fSmall_ : *fButton_;
    const float iconSize = compact ? S(12) : S(14);
    const std::wstring text(label);
    const float textWidth = measureText(g, text, font).Width;
    const float gap = S(7);
    const float total = (icon ? iconSize + gap : 0.0f) + textWidth;
    float cursor = rect.X + (rect.Width - total) / 2;
    if (icon) {
        drawGlyph(g, icon, compact ? *fIconSmall_ : *fIcon_, RectF(cursor, rect.Y, iconSize, rect.Height),
                  textColor);
        cursor += iconSize + gap;
    }
    drawText(g, text, font, RectF(cursor, rect.Y, rect.GetRight() - cursor, rect.Height), textColor,
             Align::Near, Align::Center, false);

    if (id == IdBuild && enabled && rect.Width > S(200)) {
        drawText(g, L"Ctrl+B", *fSmall_, RectF(rect.X, rect.Y, rect.Width - S(14), rect.Height),
                 Color(175, 255, 255, 255), Align::Far, Align::Center, false);
    }
    addHit(id, rect, enabled);
}

void Window::drawIconButton(Graphics& g, int id, const RectF& rect, wchar_t icon, bool enabled) {
    const bool hovered = enabled && hoverId_ == id;
    if (hovered) fillRounded(g, rect, S(7), Color(255, 30, 36, 48));
    drawGlyph(g, icon, *fIcon_, rect, enabled ? (hovered ? theme_.text : theme_.muted) : theme_.dim);
    addHit(id, rect, enabled);
}

void Window::drawAppMark(Graphics& g, const RectF& rect) {
    if (logoBitmap_) {
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.DrawImage(logoBitmap_.get(), rect);
        g.SetInterpolationMode(InterpolationModeDefault);
        return;
    }
    // Build without the resource script: fall back to the drawn mark.
    fillRounded(g, rect, rect.Width * 0.26f, theme_.accent);
    drawText(g, L"S", *fLogo_, rect, Color(255, 255, 255, 255), Align::Center, Align::Center,
             false);
}

void Window::paintHeader(Graphics& g) {
    const float width = rcHeader_.Width;
    fillBox(g, rcHeader_, theme_.header);
    drawRule(g, 0, rcHeader_.GetBottom() - 0.5f, width, rcHeader_.GetBottom() - 0.5f, theme_.border);

    drawAppMark(g, RectF(S(20), S(17), S(34), S(34)));

    drawText(g, L"Statigen Studio", *fTitle_, RectF(S(64), S(13), S(420), S(20)), theme_.text,
             Align::Near, Align::Near, false);

    const std::string source = activeSource();
    const std::wstring subtitle = source.empty() ? L"No site selected" : widen(source);
    float subtitleLimit = btnNewSite_.X - S(80);
    if (styleChip_.Width > 0.0f) subtitleLimit = std::min(subtitleLimit, styleChip_.X - S(76));
    const float subtitleWidth = std::max(S(120), subtitleLimit);
    drawText(g, subtitle, *fSubtitle_, RectF(S(64), S(34), subtitleWidth, S(16)), theme_.dim,
             Align::Near, Align::Near);

    fillRounded(g, versionChip_, S(10.5f), Color(255, 22, 26, 35));
    strokeRounded(g, versionChip_, S(10.5f), theme_.border);
    drawText(g, L"v" + widen(kVersion), *fSmall_, versionChip_, theme_.muted, Align::Center,
             Align::Center, false);

    // Style and pattern pickers: the whole chip drops down a list of the presets.
    auto drawSelect = [&](const RectF& chip, const wchar_t* caption, const std::wstring& value,
                          int fieldId) {
        if (chip.Width <= 0.0f) return;
        const bool open = openMenu_ == fieldId;
        const bool hovered = open || hoverId_ == fieldId;
        fillRounded(g, chip, S(8), hovered ? Color(255, 33, 39, 52) : Color(255, 22, 26, 35));
        strokeRounded(g, chip, S(8),
                      open ? withAlpha(theme_.accent, 190)
                           : (hovered ? theme_.border : theme_.borderSoft));
        drawText(g, caption, *fSection_, RectF(chip.X + S(10), chip.Y, S(58), chip.Height),
                 theme_.dim, Align::Near, Align::Center, false);
        drawText(g, value, *fSmall_, RectF(chip.X + S(64), chip.Y, chip.Width - S(96), chip.Height),
                 theme_.text, Align::Near, Align::Center, false);
        drawGlyph(g, kGlyphChevron, *fIconSmall_,
                  RectF(chip.GetRight() - S(26), chip.Y, S(14), chip.Height),
                  hovered ? theme_.text : theme_.muted);
        addHit(fieldId, chip);
    };
    // The paper margin is a switch rather than a list: accent follows the style,
    // classic red is the notebook margin.
    auto drawToggle = [&](const RectF& chip, const wchar_t* caption, const std::wstring& value,
                          int fieldId) {
        if (chip.Width <= 0.0f) return;
        const bool hovered = hoverId_ == fieldId;
        fillRounded(g, chip, S(8), hovered ? Color(255, 33, 39, 52) : Color(255, 22, 26, 35));
        strokeRounded(g, chip, S(8), hovered ? theme_.border : theme_.borderSoft);
        drawText(g, caption, *fSection_, RectF(chip.X + S(10), chip.Y, S(58), chip.Height),
                 theme_.dim, Align::Near, Align::Center, false);
        drawText(g, value, *fSmall_, RectF(chip.X + S(64), chip.Y, chip.Width - S(74), chip.Height),
                 theme_.text, Align::Near, Align::Center, false);
        addHit(fieldId, chip);
    };
    drawSelect(styleChip_, L"STYLE", widen(styleLabel(styleId_)), IdStyleField);
    drawSelect(patternChip_, L"PATTERN", widen(patternLabel(patternId_)), IdPatternField);
    drawToggle(marginChip_, L"MARGIN", paperMarginId_ == "red" ? L"Red" : L"Accent",
               IdPaperMarginField);

    drawIconButton(g, IdHelp, btnHelp_, kGlyphHelp);
    drawButton(g, IdNewSite, btnNewSite_, L"New site", kGlyphAdd, false, true);
}

void Window::paintSidebar(Graphics& g) {
    fillBox(g, rcSidebar_, theme_.sidebar);
    drawRule(g, rcSidebar_.GetRight() - 0.5f, rcSidebar_.Y, rcSidebar_.GetRight() - 0.5f,
             rcSidebar_.GetBottom(), theme_.border);

    drawCard(g, cardWorkspace_);
    drawCard(g, cardBuild_);
    drawCard(g, cardServe_);

    const float pad = S(14);
    const float ix = cardWorkspace_.X + pad;
    const float iw = cardWorkspace_.Width - 2 * pad;

    drawSectionLabel(g, ix, cardWorkspace_.Y + pad, iw, L"WORKSPACE");
    drawField(g, sourceField_, GetFocus() == editSource_);
    drawGlyph(g, kGlyphFolder, *fIcon_,
              RectF(sourceField_.GetRight() - S(32), sourceField_.Y + S(11), S(20), S(16)),
              hoverId_ == IdBrowseSource ? theme_.text : theme_.muted);
    addHit(IdBrowseSource, RectF(sourceField_.GetRight() - S(38), sourceField_.Y + S(3), S(36), S(32)));

    for (int i = 0; i < 2; ++i) {
        if (recentRects_[i].Height <= 0.0f) break;
        const int id = (i == 0) ? IdRecent1 : IdRecent2;
        const bool hovered = hoverId_ == id;
        if (hovered) fillRounded(g, recentRects_[i], S(6), Color(255, 30, 36, 48));
        drawGlyph(g, kGlyphFolder, *fIconSmall_,
                  RectF(recentRects_[i].X + S(2), recentRects_[i].Y, S(16), recentRects_[i].Height),
                  theme_.dim);
        const std::string path = settings_.recents[(size_t)i];
        drawText(g, fileNameOf(path), *fSmall_,
                 RectF(recentRects_[i].X + S(24), recentRects_[i].Y, recentRects_[i].Width - S(24),
                       recentRects_[i].Height),
                 hovered ? theme_.text : theme_.muted, Align::Near, Align::Center);
        addHit(id, recentRects_[i]);
    }

    drawSectionLabel(g, ix, copyrightField_.Y - S(19), iw, L"COPYRIGHT");
    drawField(g, copyrightField_, GetFocus() == editCopyright_);
    drawText(g, L"Raw HTML. Blank restores the default.", *fSmall_, copyrightHint_,
             withAlpha(theme_.dim, 220), Align::Near, Align::Center);

    drawSectionLabel(g, ix, cardBuild_.Y + pad, iw, L"BUILD");
    drawCheckRow(g, IdDrafts, optDrafts_, L"Include drafts", settings_.options.drafts);
    drawCheckRow(g, IdMinify, optMinify_, L"Minify HTML", settings_.options.minify);
    drawCheckRow(g, IdLinks, optLinks_, L"Check internal links", settings_.options.checkLinks);

    // Paper grid: a slider that only affects the squared-paper pattern.
    drawText(g, L"PAPER GRID", *fSmall_, gridLabel_, theme_.dim, Align::Near, Align::Center, false);
    drawText(g, std::to_wstring(paperGridValue_) + L" px", *fSmall_, gridLabel_, theme_.text,
             Align::Far, Align::Center, false);
    const float inset = S(9);
    const float trackY = gridTrack_.Y + gridTrack_.Height / 2;
    const float x0 = gridTrack_.X + inset;
    const float x1 = gridTrack_.GetRight() - inset;
    fillRounded(g, RectF(x0, trackY - S(2), x1 - x0, S(4)), S(2), theme_.border);
    const float ratio = static_cast<float>(paperGridValue_ - 8) / 56.0f;
    const float knob = x0 + ratio * (x1 - x0);
    fillRounded(g, RectF(x0, trackY - S(2), knob - x0, S(4)), S(2), theme_.accent);
    addHit(IdPaperGridTrack, gridTrack_);

    // Common densities double as both tick marks and clickable presets.
    for (int i = 0; i < 4; ++i) {
        const int id = static_cast<int>(IdPaperGrid16) + i;
        const float tickX = x0 + static_cast<float>(kPaperGridPresets[i] - 8) / 56.0f * (x1 - x0);
        const bool active = paperGridValue_ == kPaperGridPresets[i];
        const bool hovered = hoverId_ == id;
        drawRule(g, tickX, trackY - S(5), tickX, trackY + S(5),
                 active ? theme_.accent : (hovered ? theme_.text : withAlpha(theme_.muted, 150)));
        const RectF label(tickX - S(12), gridTrack_.GetBottom(), S(24), S(12));
        drawText(g, std::to_wstring(kPaperGridPresets[i]), *fSmall_, label,
                 active ? theme_.accent : (hovered ? theme_.text : theme_.dim), Align::Center,
                 Align::Center, false);
        addHit(id, RectF(tickX - S(12), gridTrack_.GetBottom(), S(24), S(12)));
    }

    SolidBrush thumb(theme_.text);
    g.FillEllipse(&thumb, knob - S(5), trackY - S(5), S(10), S(10));

    drawField(g, outputField_, GetFocus() == editOutput_);
    drawText(g, L"Leave empty to use statigen.toml", *fSmall_, outputHint_,
             withAlpha(theme_.dim, 220), Align::Near, Align::Center);

    drawButton(g, IdBuild, buildButton_, L"Build site", kGlyphBolt, true,
               !building_ && !servingUi_);

    drawSectionLabel(g, ix, cardServe_.Y + pad, iw, L"SERVE");
    drawField(g, portField_, GetFocus() == editPort_);
    drawField(g, hostField_, GetFocus() == editHost_);
    drawCheckRow(g, IdWatch, optWatch_, L"Rebuild on change", settings_.options.watch);

    drawButton(g, IdServe, serveButton_, servingUi_ ? L"Stop server" : L"Start server",
               servingUi_ ? kGlyphStop : kGlyphPlay, false, !building_);
    drawButton(g, IdOpenBrowser, openButton_, L"Open", kGlyphOpen, false,
               !serveUrl_.empty() || !outputDir_.empty());

    const Color dotColor = servingUi_ ? theme_.success : (building_ ? theme_.accent : theme_.dim);
    SolidBrush dot(dotColor);
    g.FillEllipse(&dot, serveStatus_.X, serveStatus_.Y + S(6), S(7), S(7));
    std::wstring status;
    if (servingUi_) {
        status = boundPort_ > 0 ? widen(serveUrl_) : L"Starting\x2026";
    } else {
        status = L"Not running";
    }
    drawText(g, status, *fSmall_,
             RectF(serveStatus_.X + S(14), serveStatus_.Y, serveStatus_.Width - S(14),
                   serveStatus_.Height),
             servingUi_ ? theme_.success : theme_.dim, Align::Near, Align::Center);
}

void Window::paintConsole(Graphics& g) {
    fillRounded(g, rcConsolePanel_, S(12), theme_.card);
    strokeRounded(g, rcConsolePanel_, S(12), theme_.border);
    drawRule(g, consoleToolbar_.X + S(1), consoleToolbar_.GetBottom() - 0.5f,
             consoleToolbar_.GetRight() - S(1), consoleToolbar_.GetBottom() - 0.5f, theme_.borderSoft);

    drawText(g, L"Output", *fBodyStrong_,
             RectF(rcConsolePanel_.X + S(18), rcConsolePanel_.Y, S(60), S(46)), theme_.text,
             Align::Near, Align::Center, false);

    const wchar_t* chipLabel = building_ ? L"Building" : (servingUi_ ? L"Serving" : L"Idle");
    const Color tone = building_ ? theme_.accent : (servingUi_ ? theme_.success : theme_.muted);
    fillRounded(g, consoleChip_, S(11), withAlpha(tone, 24));
    strokeRounded(g, consoleChip_, S(11), withAlpha(tone, 64));
    SolidBrush chipDot(tone);
    g.FillEllipse(&chipDot, consoleChip_.X + S(11), consoleChip_.Y + S(8), S(6), S(6));
    drawText(g, chipLabel, *fSmall_,
             RectF(consoleChip_.X + S(22), consoleChip_.Y, consoleChip_.Width - S(26),
                   consoleChip_.Height),
             tone, Align::Near, Align::Center, false);

    drawButton(g, IdClear, clearButton_, L"Clear", kGlyphDelete, false, true);
    drawButton(g, IdCopy, copyButton_, L"Copy", kGlyphCopy, false, true);
    drawButton(g, IdOpenFolder, openFolderButton_, L"Open output", kGlyphOpen, false,
               !outputDir_.empty());
}

void Window::paintStatusBar(Graphics& g) {
    fillBox(g, rcStatusBar_, theme_.header);
    drawRule(g, 0, rcStatusBar_.Y + 0.5f, rcStatusBar_.GetRight(), rcStatusBar_.Y + 0.5f,
             theme_.border);

    float x = S(20);
    if (!themeToast_.empty()) {
        const Color tone = themeToastError_ ? theme_.danger : theme_.accent;
        const float width = measureText(g, themeToast_, *fSmall_).Width + S(28);
        fillRounded(g, RectF(x, rcStatusBar_.Y + S(15), width, S(22)), S(11),
                    withAlpha(tone, 24));
        strokeRounded(g, RectF(x, rcStatusBar_.Y + S(15), width, S(22)), S(11),
                      withAlpha(tone, 64));
        drawText(g, themeToast_, *fSmall_, RectF(x + S(14), rcStatusBar_.Y + S(15),
                                                width - S(20), S(22)),
                 tone, Align::Near, Align::Center, false);
    } else if (lastBuild_.ok) {
        SolidBrush dot(theme_.success);
        g.FillEllipse(&dot, x, rcStatusBar_.Y + S(23), S(7), S(7));
        x += S(14);
        std::wostringstream text;
        text << lastBuild_.stats.pages << L" pages";
        if (lastBuild_.stats.sections > 0) text << L"  \xC2\xB7  " << lastBuild_.stats.sections << L" sections";
        if (lastBuild_.stats.tagPages > 0) text << L"  \xC2\xB7  " << lastBuild_.stats.tagPages << L" tag pages";
        if (lastBuild_.stats.assets > 0) text << L"  \xC2\xB7  " << lastBuild_.stats.assets << L" assets";
        wchar_t seconds[32];
        swprintf(seconds, 32, L"%.3f s", lastBuild_.stats.seconds);
        text << L"  \xC2\xB7  " << seconds;
        drawText(g, text.str(), *fSmall_, RectF(x, rcStatusBar_.Y, S(560), rcStatusBar_.Height),
                 theme_.muted, Align::Near, Align::Center);
    } else {
        drawText(g, L"No build yet", *fSmall_, RectF(x, rcStatusBar_.Y, S(200), rcStatusBar_.Height),
                 theme_.dim, Align::Near, Align::Center);
    }

    float right = rcStatusBar_.GetRight() - S(20);
    if (lastBuild_.ok && lastBuild_.stats.brokenLinks > 0) {
        const std::wstring broken =
            std::to_wstring(lastBuild_.stats.brokenLinks) + L" broken link" +
            (lastBuild_.stats.brokenLinks == 1 ? L"" : L"s");
        const float width = measureText(g, broken, *fSmall_).Width + S(22);
        fillRounded(g, RectF(right - width, rcStatusBar_.Y + S(15), width, S(22)), S(11),
                    withAlpha(theme_.danger, 26));
        drawText(g, broken, *fSmall_, RectF(right - width, rcStatusBar_.Y + S(15), width, S(22)),
                 theme_.danger, Align::Center, Align::Center, false);
        right -= width + S(12);
    } else if (lastBuild_.ok && !lastBuild_.warnings.empty()) {
        const std::wstring warnings =
            std::to_wstring(lastBuild_.warnings.size()) + L" warning" +
            (lastBuild_.warnings.size() == 1 ? L"" : L"s");
        const float width = measureText(g, warnings, *fSmall_).Width + S(22);
        fillRounded(g, RectF(right - width, rcStatusBar_.Y + S(15), width, S(22)), S(11),
                    withAlpha(theme_.warn, 24));
        drawText(g, warnings, *fSmall_, RectF(right - width, rcStatusBar_.Y + S(15), width, S(22)),
                 theme_.warn, Align::Center, Align::Center, false);
        right -= width + S(12);
    }
    if (!outputDir_.empty()) {
        const float width = S(320);
        drawText(g, widen(outputDir_), *fSmall_,
                 RectF(right - width, rcStatusBar_.Y, width, rcStatusBar_.Height), theme_.dim,
                 Align::Far, Align::Center);
    }
}

void Window::paintModal(Graphics& g) {
    RECT client{};
    GetClientRect(hwnd_, &client);
    const float width = (float)client.right;
    const float height = (float)client.bottom;
    fillBox(g, RectF(0, 0, width, height), Color(160, 5, 7, 11));
    addHit(IdModalBackdrop, RectF(0, 0, width, height));
    if (modalPanel_.Width > 0.0f) hits_.emplace_back(IdNone, modalPanel_);

    fillRounded(g, modalPanel_, S(14), theme_.card);
    strokeRounded(g, modalPanel_, S(14), theme_.border);
    const float mp = S(26);

    if (modal_ == Modal::About) {
        drawAppMark(g, RectF(modalPanel_.X + mp, modalPanel_.Y + S(17), S(40), S(40)));
        drawText(g, L"Statigen Studio", *fModalTitle_,
                 RectF(modalPanel_.X + mp + S(52), modalPanel_.Y + S(24), S(320), S(26)),
                 theme_.text, Align::Near, Align::Center, false);
        drawText(g, L"A native front end for the Statigen static site generator.", *fSmall_,
                 RectF(modalPanel_.X + mp + S(52), modalPanel_.Y + S(54),
                       modalPanel_.Width - 2 * mp - S(52), S(18)),
                 theme_.muted, Align::Near, Align::Center, false);

        const float chipWidth = S(74);
        RectF chip(modalPanel_.GetRight() - mp - chipWidth, modalPanel_.Y + S(26), chipWidth, S(22));
        fillRounded(g, chip, S(11), Color(255, 22, 26, 35));
        strokeRounded(g, chip, S(11), theme_.border);
        drawText(g, L"v" + widen(kVersion), *fSmall_, chip, theme_.muted, Align::Center,
                 Align::Center, false);

        float y = modalPanel_.Y + S(92);
        drawRule(g, modalPanel_.X + mp, y, modalPanel_.GetRight() - mp, y, theme_.borderSoft);
        y += S(16);
        drawText(g, L"COMMANDS", *fSection_, RectF(modalPanel_.X + mp, y, S(200), S(13)),
                 theme_.dim, Align::Near, Align::Center, false);
        y += S(22);

        struct Row {
            const wchar_t* label;
            std::wstring value;
        };
        const std::string source = activeSource();
        const std::wstring quoted = source.empty() ? L"<site>" : L"\"" + widen(source) + L"\"";
        const Row rows[] = {
            {L"Build site", L"statigen build -s " + quoted},
            {L"Dev server", L"statigen serve -s " + quoted},
            {L"New site", L"statigen init <folder>"},
        };
        for (const auto& row : rows) {
            drawText(g, row.label, *fBody_,
                     RectF(modalPanel_.X + mp, y, S(120), S(22)), theme_.muted, Align::Near,
                     Align::Center, false);
            drawText(g, row.value, *fSmall_,
                     RectF(modalPanel_.X + mp + S(130), y, modalPanel_.Width - 2 * mp - S(130), S(22)),
                     theme_.text, Align::Near, Align::Center);
            y += S(24);
        }

        y += S(8);
        drawRule(g, modalPanel_.X + mp, y, modalPanel_.GetRight() - mp, y, theme_.borderSoft);
        y += S(16);
        drawText(g, L"SHORTCUTS", *fSection_, RectF(modalPanel_.X + mp, y, S(200), S(13)),
                 theme_.dim, Align::Near, Align::Center, false);
        y += S(22);
        const wchar_t* shortcuts[] = {
            L"Ctrl+B  \xB7  build the site",
            L"Ctrl+R  \xB7  start or stop the dev server",
            L"Ctrl+O  \xB7  choose a site folder",
            L"Ctrl+L  \xB7  clear the output log",
            L"F5      \xB7  rebuild",
        };
        for (const wchar_t* line : shortcuts) {
            drawText(g, line, *fSmall_, RectF(modalPanel_.X + mp, y, modalPanel_.Width - 2 * mp, S(20)),
                     theme_.muted, Align::Near, Align::Center, false);
            y += S(21);
        }

        y += S(10);
        drawRule(g, modalPanel_.X + mp, y, modalPanel_.GetRight() - mp, y, theme_.borderSoft);
        y += S(16);
        drawText(g, L"CREDITS", *fSection_, RectF(modalPanel_.X + mp, y, S(200), S(13)),
                 theme_.dim, Align::Near, Align::Center, false);
        y += S(22);
        // Wording mirrors the version resource in assets/statigen-studio.rc.
        struct Credit {
            const wchar_t* label;
            const std::wstring value;
            const wchar_t* url;  // null unless the row opens something
            int id;
        };
        const Credit credits[] = {
            {L"Version", widen(kVersion), nullptr, IdCreditVersion},
            {L"Copyright", kCopyrightLine, nullptr, IdCreditCopyright},
            {L"Website", kProjectUrl, kProjectUrl, IdModalWebsite},
        };
        for (const auto& row : credits) {
            drawText(g, row.label, *fBody_,
                     RectF(modalPanel_.X + mp, y, S(120), S(22)), theme_.muted, Align::Near,
                     Align::Center, false);
            const RectF value(modalPanel_.X + mp + S(130), y,
                              modalPanel_.Width - 2 * mp - S(130), S(22));
            const bool hovered = hoverId_ == row.id;
            const float width = measureText(g, row.value, *fSmall_).Width;
            if (!row.url) {
                // Plain values take on the link colour on hover; a click copies them.
                drawText(g, row.value, *fSmall_, value, hovered ? theme_.accent : theme_.text,
                         Align::Near, Align::Center, false);
                addHit(row.id, RectF(value.X, value.Y, width, value.Height));
            } else {
                drawText(g, row.value, *fSmall_, value, hovered ? theme_.text : theme_.accent,
                         Align::Near, Align::Center, false);
                drawRule(g, value.X, value.Y + S(17), value.X + width, value.Y + S(17),
                         hovered ? theme_.text : withAlpha(theme_.accent, 200));
                addHit(IdModalWebsite, RectF(value.X, value.Y, width, value.Height));

                // Copy the address for pasting somewhere else.
                const RectF copy(modalPanel_.GetRight() - mp - S(24), value.Y + S(1), S(24), S(20));
                drawIconButton(g, IdModalCopyUrl, copy,
                               urlCopiedTicks_ > 0 ? kGlyphCheck : kGlyphCopy);
            }
            y += S(24);
        }

        drawText(g, L"LICENCE", *fSection_,
                 RectF(licenceBox_.X, licenceBox_.Y - S(25), S(200), S(13)), theme_.dim,
                 Align::Near, Align::Center, false);
        fillRounded(g, licenceBox_, S(8), theme_.input);
        strokeRounded(g, licenceBox_, S(8), theme_.border);

        drawButton(g, IdModalCopyCli, modalSecondary_, L"Copy CLI command", kGlyphCopy, false, true);
        drawButton(g, IdModalClose, modalPrimary_, L"Close", 0, true, true);
    } else if (modal_ == Modal::NewSite) {
        drawText(g, L"Create a new site", *fModalTitle_,
                 RectF(modalPanel_.X + S(24), modalPanel_.Y + S(22), S(400), S(26)), theme_.text,
                 Align::Near, Align::Center, false);
        drawText(g, L"A starter site is written into the folder below.", *fSmall_,
                 RectF(modalPanel_.X + S(24), modalPanel_.Y + S(54), modalPanel_.Width - S(48), S(18)),
                 theme_.muted, Align::Near, Align::Center, false);
        drawText(g, L"Folder", *fSection_,
                 RectF(modalPanel_.X + S(24), modalPanel_.Y + S(80), S(200), S(13)), theme_.dim,
                 Align::Near, Align::Center, false);

        drawField(g, modalField_, GetFocus() == editNewSite_);
        drawGlyph(g, kGlyphFolder, *fIcon_,
                  RectF(modalField_.GetRight() - S(32), modalField_.Y + S(12), S(20), S(16)),
                  hoverId_ == IdModalBrowse ? theme_.text : theme_.muted);
        addHit(IdModalBrowse, RectF(modalField_.GetRight() - S(38), modalField_.Y + S(4), S(36), S(32)));

        drawText(g, L"Creates statigen.toml, templates, content and CSS. The folder must be empty.",
                 *fSmall_, modalHint_, theme_.dim, Align::Near, Align::Center);

        drawButton(g, IdModalCancel, modalSecondary_, L"Cancel", 0, false, true);
        drawButton(g, IdModalCreate, modalPrimary_, L"Create site", kGlyphAdd, true, true);
    }
}

LRESULT Window::handle(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT paintStruct{};
            HDC dc = BeginPaint(hwnd_, &paintStruct);
            paint(dc);
            EndPaint(hwnd_, &paintStruct);
            return 0;
        }

        case WM_SIZE:
            closeThemeMenu();
            layout();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;

        case WM_MOVE:
            closeThemeMenu();
            return 0;

        case WM_ACTIVATE:
            if (LOWORD(wParam) == WA_INACTIVE) closeThemeMenu();
            return 0;

        case WM_GETMINMAXINFO: {
            auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
            info->ptMinTrackSize.x = (LONG)S(1060);
            info->ptMinTrackSize.y = (LONG)S(900);
            return 0;
        }

        case WM_MOUSEMOVE: {
            if (!ready_) return 0;
            POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            if (gridDragging_ && (wParam & MK_LBUTTON)) {
                setPaperGridFromX(static_cast<float>(point.x));
                return 0;
            }
            const int id = hitTest(point);
            if (id != hoverId_) {
                hoverId_ = id;
                SetCursor(LoadCursorW(nullptr, id ? IDC_HAND : IDC_ARROW));
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            if (!trackingMouse_) {
                TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd_, 0};
                TrackMouseEvent(&track);
                trackingMouse_ = true;
            }
            return 0;
        }

        case WM_MOUSELEAVE:
            trackingMouse_ = false;
            if (hoverId_ != IdNone) {
                hoverId_ = IdNone;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;

        case WM_SETCURSOR:
            if (LOWORD(lParam) == HTCLIENT && ready_) {
                POINT point{};
                GetCursorPos(&point);
                ScreenToClient(hwnd_, &point);
                SetCursor(LoadCursorW(nullptr, hitTest(point) ? IDC_HAND : IDC_ARROW));
                return TRUE;
            }
            break;

        case WM_LBUTTONDOWN: {
            if (!ready_) return 0;
            POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            if (openMenu_ != 0) {
                // Keep the pattern list open while its paper preview is being
                // adjusted, so the swatch follows the slider live. Other clicks
                // outside the list dismiss it as usual.
                const int target = hitTest(point);
                const bool paperControl = target == IdPaperGridTrack ||
                                          (target >= IdPaperGrid16 && target <= IdPaperGrid48);
                if (openMenu_ != IdPatternField || !paperControl) {
                    closeThemeMenu();
                    return 0;
                }
            }
            pressedId_ = hitTest(point);
            if (pressedId_ == IdPaperGridTrack) {
                // The slider drags: the value follows the pointer until release.
                gridDragging_ = true;
                pressedId_ = IdNone;
                SetCapture(hwnd_);
                setPaperGridFromX(static_cast<float>(point.x));
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
            if (pressedId_ != IdNone) SetCapture(hwnd_);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        case WM_RBUTTONUP: {
            if (!ready_) return 0;
            if (openMenu_ != 0) {
                closeThemeMenu();
                return 0;
            }
            const POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            // Credit rows can be acted on without going near a browser.
            const int id = hitTest(point);
            if (id != IdModalWebsite && id != IdCreditVersion && id != IdCreditCopyright) break;
            HMENU menu = CreatePopupMenu();
            if (!menu) return 0;
            if (id == IdModalWebsite) {
                AppendMenuW(menu, MF_STRING, 1, L"Open in browser");
                AppendMenuW(menu, MF_STRING, 2, L"Copy link");
            } else {
                AppendMenuW(menu, MF_STRING, 2, L"Copy value");
            }
            POINT screen = point;
            ClientToScreen(hwnd_, &screen);
            SetForegroundWindow(hwnd_);
            const int command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY,
                                               screen.x, screen.y, 0, hwnd_, nullptr);
            DestroyMenu(menu);
            if (command == 1) openProjectUrl();
            else if (command == 2) {
                if (id == IdModalWebsite) copyProjectUrl();
                else copyCreditValue(id);
            }
            return 0;
        }

        case WM_LBUTTONUP: {
            if (!ready_) return 0;
            if (gridDragging_) {
                finishPaperGridDrag();
                ReleaseCapture();
                return 0;
            }
            const int pressed = pressedId_;
            pressedId_ = IdNone;
            ReleaseCapture();
            POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            const int id = hitTest(point);
            if (id != IdNone && id == pressed) click(id);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        case WM_CTLCOLOREDIT: {
            HDC dc = reinterpret_cast<HDC>(wParam);
            SetTextColor(dc, RGB(231, 234, 240));
            SetBkColor(dc, toColorRef(theme_.input));
            return reinterpret_cast<LRESULT>(inputBrush_);
        }

        case WM_COMMAND: {
            const int id = LOWORD(wParam);
            const int code = HIWORD(wParam);
            if (code == EN_SETFOCUS || code == EN_KILLFOCUS || code == EN_CHANGE) {
                if (id == IdPort || code != EN_CHANGE) InvalidateRect(hwnd_, nullptr, FALSE);
                if (id == IdSource && code == EN_CHANGE) loadCopyrightField(activeSource());
                if ((id == IdSource || id == IdOutput) && code == EN_CHANGE && servingUi_) {
                    // Wait for the path to settle before restarting the server.
                    SetTimer(hwnd_, kTimerPathChange, kPathChangeDelayMs, nullptr);
                }
                if (id == IdCopyright && code == EN_KILLFOCUS) saveCopyright();
            }
            return 0;
        }

        case WM_TIMER:
            if (wParam == kTimerPathChange) {
                if (building_) {
                    SetTimer(hwnd_, kTimerPathChange, 400, nullptr);
                    return 0;
                }
                KillTimer(hwnd_, kTimerPathChange);
                restartServeForPathChange();
                return 0;
            }
            if (wParam == kTimerTick) {
                if (servingUi_ && !controller_.serving()) {
                    servingUi_ = false;
                    serveUrl_.clear();
                    boundPort_ = 0;
                    appendLog(LogLevel::Muted, "Server stopped.");
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
                if (urlCopiedTicks_ > 0 && --urlCopiedTicks_ == 0) {
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
                if (themeToastTicks_ > 0 && --themeToastTicks_ == 0) {
                    themeToast_.clear();
                    themeReloadPending_ = false;
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
                return 0;
            }
            break;

        case kMsgLog: {
            std::unique_ptr<LogPayload> payload(reinterpret_cast<LogPayload*>(lParam));
            if (payload) {
                appendLog(payload->level, payload->text);
                if (themeReloadPending_) {
                    const std::string line = trim(payload->text);
                    if (line == "rebuilt") {
                        themeReloadPending_ = false;
                        themeToast_ = L"Theme updated \xC2\xB7 preview reloaded";
                        themeToastError_ = false;
                        themeToastTicks_ = 8;
                        InvalidateRect(hwnd_, nullptr, FALSE);
                    } else if (line.rfind("build failed", 0) == 0) {
                        themeReloadPending_ = false;
                        themeToast_ = L"Theme rebuild failed";
                        themeToastError_ = true;
                        themeToastTicks_ = 12;
                        InvalidateRect(hwnd_, nullptr, FALSE);
                    }
                }
            }
            return 0;
        }

        case kMsgBuildDone: {
            std::unique_ptr<BuildOutcome> outcome(reinterpret_cast<BuildOutcome*>(lParam));
            if (buildThread_.joinable()) buildThread_.join();
            building_ = false;
            if (outcome) onBuildDone(std::move(*outcome));
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }

        case kMsgListening:
            onListening((int)wParam);
            return 0;

        case WM_CLOSE:
            saveCopyright();
            saveSettingsNow();
            controller_.stopServe();
            if (buildThread_.joinable()) buildThread_.join();
            DestroyWindow(hwnd_);
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd_, kTimerTick);
            KillTimer(hwnd_, kTimerPathChange);
            PostQuitMessage(0);
            return 0;

        default:
            break;
    }
    return DefWindowProcW(hwnd_, message, wParam, lParam);
}

bool Window::handleAccelerator(const MSG& message) {
    if (message.message != WM_KEYDOWN && message.message != WM_SYSKEYDOWN) return false;
    const bool control = (GetKeyState(VK_CONTROL) & 0x8000) != 0;

    if (openMenu_ != 0) {
        const bool style = openMenu_ == IdStyleField;
        const int count = static_cast<int>((style ? themeStyles() : themePatterns()).size());
        const int base = style ? IdStyleItem : IdPatternItem;
        int index = (hoverId_ >= base && hoverId_ < base + count) ? hoverId_ - base
                                                                  : selectedThemeIndex(openMenu_);
        if (message.wParam == VK_ESCAPE) {
            closeThemeMenu();
            return true;
        }
        if (message.wParam == VK_DOWN || message.wParam == VK_UP) {
            index = (index + (message.wParam == VK_DOWN ? 1 : count - 1)) % count;
            hoverId_ = base + index;
            renderThemeMenu();
            return true;
        }
        if (message.wParam == VK_RETURN) {
            selectThemeItem(openMenu_, index);
            return true;
        }
    }

    if (modal_ != Modal::None) {
        if (message.wParam == VK_ESCAPE) {
            closeModal();
            return true;
        }
        if (message.wParam == VK_RETURN && modal_ == Modal::NewSite) {
            doCreateSite();
            return true;
        }
        return false;
    }

    if (message.wParam == VK_F5) {
        doBuild();
        return true;
    }
    if (message.wParam == VK_RETURN) {
        if (GetFocus() == editSource_ || GetFocus() == editOutput_ ||
            GetFocus() == editCopyright_) {
            doBuild();
            return true;
        }
        return false;
    }
    if (!control) return false;
    switch (message.wParam) {
        case 'B':
            doBuild();
            return true;
        case 'R':
            doServeToggle();
            return true;
        case 'L':
            doClearLog();
            return true;
        case 'O':
            doBrowseSource();
            return true;
        case 'H':
            openModal(Modal::About);
            return true;
        default:
            return false;
    }
}

void Window::click(int id) {
    switch (id) {
        case IdBrowseSource:
            doBrowseSource();
            break;
        case IdRecent1:
        case IdRecent2: {
            const int index = (id == IdRecent1) ? 0 : 1;
            if (index < (int)settings_.recents.size()) {
                const std::string path = settings_.recents[(size_t)index];
                saveCopyright();
                setFieldText(editSource_, path);
                settings_.options.source = path;
                siteTitle_.clear();
                Config config;
                std::string error;
                if (loadConfig(path, config, error)) siteTitle_ = config.title;
                loadCopyrightField(path);
                saveSettingsNow();
                refreshTitle();
                appendLog(LogLevel::Muted, "Site: " + path);
            }
            break;
        }
        case IdDrafts:
            settings_.options.drafts = !settings_.options.drafts;
            saveSettingsNow();
            break;
        case IdMinify:
            settings_.options.minify = !settings_.options.minify;
            saveSettingsNow();
            break;
        case IdLinks:
            settings_.options.checkLinks = !settings_.options.checkLinks;
            saveSettingsNow();
            break;
        case IdWatch:
            settings_.options.watch = !settings_.options.watch;
            saveSettingsNow();
            break;
        case IdBuild:
            doBuild();
            break;
        case IdServe:
            doServeToggle();
            break;
        case IdOpenBrowser:
            doOpenBrowser();
            break;
        case IdNewSite:
            openModal(Modal::NewSite);
            break;
        case IdHelp:
            openModal(Modal::About);
            break;
        case IdClear:
            doClearLog();
            break;
        case IdCopy:
            doCopyLog();
            break;
        case IdOpenFolder:
            doOpenOutput();
            break;
        case IdPaperGrid16:
        case IdPaperGrid24:
        case IdPaperGrid32:
        case IdPaperGrid48:
            applyPaperGridPreset(kPaperGridPresets[id - IdPaperGrid16]);
            break;
        case IdModalBackdrop:
        case IdModalCancel:
        case IdModalClose:
            closeModal();
            break;
        case IdModalBrowse:
            doBrowseNewSite();
            break;
        case IdModalCreate:
            doCreateSite();
            break;
        case IdModalCopyCli:
            doCopyCliCommand();
            break;
        case IdModalWebsite:
            openProjectUrl();
            break;
        case IdModalCopyUrl:
            copyProjectUrl();
            break;
        case IdStyleField:
            openThemeMenu(IdStyleField);
            break;
        case IdPatternField:
            openThemeMenu(IdPatternField);
            break;
        case IdPaperMarginField:
            togglePaperMargin();
            break;
        case IdCreditVersion:
        case IdCreditCopyright:
            copyCreditValue(id);
            break;
        default:
            break;
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void Window::doBuild() {
    saveCopyright();
    if (building_ || controller_.serving()) {
        appendLog(LogLevel::Warn, "Stop the dev server before running a build.");
        return;
    }
    const AppOptions options = collectOptions();
    if (options.source.empty()) {
        appendLog(LogLevel::Warn, "Choose a site folder first.");
        return;
    }
    if (buildThread_.joinable()) buildThread_.join();

    building_ = true;
    appendLog(LogLevel::Accent, "Building " + options.source);
    InvalidateRect(hwnd_, nullptr, FALSE);

    buildThread_ = std::thread([this, options]() {
        BuildOutcome outcome = controller_.build(options);
        PostMessageW(hwnd_, kMsgBuildDone, 0, reinterpret_cast<LPARAM>(new BuildOutcome(std::move(outcome))));
    });
}

void Window::onBuildDone(BuildOutcome outcome) {
    lastBuild_ = std::move(outcome);
    if (!lastBuild_.ok) {
        appendLog(LogLevel::Error, lastBuild_.error);
        return;
    }

    outputDir_ = lastBuild_.outputDir;
    if (!lastBuild_.title.empty()) siteTitle_ = lastBuild_.title;
    appendLog(LogLevel::Ok, "Built " + Controller::summaryLine(lastBuild_.stats));
    for (const auto& note : lastBuild_.notes) appendLog(LogLevel::Muted, note);

    const size_t limit = 12;
    for (size_t i = 0; i < lastBuild_.warnings.size() && i < limit; ++i) {
        appendLog(LogLevel::Warn, lastBuild_.warnings[i]);
    }
    if (lastBuild_.warnings.size() > limit) {
        appendLog(LogLevel::Warn,
                  "...and " + std::to_string(lastBuild_.warnings.size() - limit) + " more warnings");
    }
    if (lastBuild_.stats.brokenLinks > 0) {
        appendLog(LogLevel::Error,
                  std::to_string(lastBuild_.stats.brokenLinks) + " broken internal link(s)");
    }
    appendLog(LogLevel::Muted, "Output: " + outputDir_);

    rememberSite(activeSource());
    saveSettingsNow();
    refreshTitle();
}

void Window::doServeToggle() {
    saveCopyright();
    if (controller_.serving()) {
        appendLog(LogLevel::Muted, "Stopping the dev server...");
        controller_.stopServe();
        servingUi_ = false;
        serveUrl_.clear();
        boundPort_ = 0;
        servedSource_.clear();
        servedOutput_.clear();
        appendLog(LogLevel::Muted, "Server stopped.");
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    if (building_) {
        appendLog(LogLevel::Warn, "Wait for the current build to finish.");
        return;
    }
    const AppOptions options = collectOptions();
    if (options.source.empty()) {
        appendLog(LogLevel::Warn, "Choose a site folder first.");
        return;
    }
    startServer(options);
}

bool Window::startServer(const AppOptions& options, bool restart) {
    appendLog(LogLevel::Accent, "Starting the dev server...");
    std::string error;
    auto logger = [this](LogLevel level, const std::string& text) {
        PostMessageW(hwnd_, kMsgLog, 0, reinterpret_cast<LPARAM>(new LogPayload{level, text}));
    };
    auto listening = [this](int port) { PostMessageW(hwnd_, kMsgListening, (WPARAM)port, 0); };

    const bool started = restart
                             ? controller_.restartServe(options, logger, listening, error)
                             : controller_.startServe(options, logger, listening, error);
    if (!started) {
        appendLog(LogLevel::Error, error);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return false;
    }
    servingUi_ = true;
    servedSource_ = options.source;
    servedOutput_ = options.outputOverride;
    rememberSite(options.source);
    saveSettingsNow();
    InvalidateRect(hwnd_, nullptr, FALSE);
    return true;
}

void Window::restartServeForPathChange() {
    if (!servingUi_ && !controller_.serving()) return;
    const AppOptions options = collectOptions();
    if (options.source.empty() || !siteLooksValid(options.source)) return;
    if (options.source == servedSource_ && options.outputOverride == servedOutput_) return;

    appendLog(LogLevel::Muted, "Site paths changed, restarting the dev server...");
    servingUi_ = false;
    serveUrl_.clear();
    boundPort_ = 0;
    servedSource_.clear();
    servedOutput_.clear();
    startServer(options, true);
}

void Window::onListening(int port) {
    boundPort_ = port;
    const std::string output = controller_.servedOutputDir();
    if (!output.empty()) outputDir_ = output;
    const AppOptions options = collectOptions();
    serveUrl_ = "http://" + options.host + ":" + std::to_string(port) + "/";
    appendLog(LogLevel::Accent, "Ready at " + serveUrl_);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void Window::doOpenBrowser() {
    std::wstring target;
    if (!serveUrl_.empty()) {
        target = widen(serveUrl_);
    } else if (!outputDir_.empty()) {
        const fs::path index = toPath(outputDir_) / "index.html";
        if (isRegularFile(index)) target = index.wstring();
        else target = toPath(outputDir_).wstring();
    }
    if (target.empty()) {
        appendLog(LogLevel::Warn, "Build the site first.");
        return;
    }
    ShellExecuteW(hwnd_, L"open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void Window::doOpenOutput() {
    if (outputDir_.empty() || !isDirectory(toPath(outputDir_))) {
        appendLog(LogLevel::Warn, "The output folder does not exist yet.");
        return;
    }
    ShellExecuteW(hwnd_, L"open", toPath(outputDir_).wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void Window::doBrowseSource() {
    saveCopyright();
    std::wstring folder;
    if (!pickFolder(hwnd_, L"Select the site folder", folder)) return;
    const std::string path = narrow(folder);
    setFieldText(editSource_, path);
    settings_.options.source = path;
    siteTitle_.clear();
    Config config;
    std::string error;
    if (loadConfig(path, config, error)) siteTitle_ = config.title;
    loadCopyrightField(path);
    refreshTitle();
    saveSettingsNow();
    appendLog(LogLevel::Muted, "Site: " + path);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void Window::doBrowseOutput() {
    std::wstring folder;
    if (!pickFolder(hwnd_, L"Select the output folder", folder)) return;
    setFieldText(editOutput_, narrow(folder));
    saveSettingsNow();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void Window::doBrowseNewSite() {
    std::wstring folder;
    if (!pickFolder(hwnd_, L"Select a parent folder for the new site", folder)) return;
    setFieldText(editNewSite_, narrow(folder));
    layout();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void Window::doCreateSite() {
    saveCopyright();
    const std::string directory = trim(narrow(fieldText(editNewSite_)));
    if (directory.empty()) {
        appendLog(LogLevel::Warn, "Choose a folder for the new site.");
        return;
    }
    std::string error;
    if (!controller_.createSite(directory, error)) {
        appendLog(LogLevel::Error, error);
        return;
    }
    appendLog(LogLevel::Ok, "Created a starter site in " + directory);
    setFieldText(editSource_, directory);
    settings_.options.source = directory;
    siteTitle_.clear();
    Config config;
    if (loadConfig(directory, config, error)) siteTitle_ = config.title;
    loadCopyrightField(directory);
    rememberSite(directory);
    saveSettingsNow();
    closeModal();
    refreshTitle();
    InvalidateRect(hwnd_, nullptr, FALSE);
    doBuild();
}

void Window::doClearLog() {
    if (console_) SetWindowTextW(console_, L"");
    appendLog(LogLevel::Muted, "Output cleared.");
}

void Window::doCopyLog() {
    if (!console_) return;
    SendMessageW(console_, EM_SETSEL, 0, -1);
    SendMessageW(console_, WM_COPY, 0, 0);
    SendMessageW(console_, EM_SETSEL, -1, -1);
    appendLog(LogLevel::Muted, "Log copied to the clipboard.");
}

void Window::doCopyCliCommand() {
    const AppOptions options = collectOptions();
    std::string command = "statigen build -s \"" + options.source + "\"";
    if (!options.outputOverride.empty()) command += " -o \"" + options.outputOverride + "\"";
    if (options.drafts) command += " --drafts";
    if (options.minify) command += " --minify";
    if (options.checkLinks) command += " --check-links";
    if (!options.style.empty()) command += " --style " + options.style;
    if (!options.pattern.empty()) command += " --pattern " + options.pattern;
    if (paperMarginId_ == "red") command += " --paper-margin red";
    // The slider always has a concrete density, including when it follows the
    // site's configuration; the copied command should reproduce that value.
    command += " --paper-grid " + std::to_string(paperGridValue_);
    copyToClipboard(hwnd_, widen(command));
    appendLog(LogLevel::Muted, "Copied: " + command);
}

void Window::openProjectUrl() {
    const HINSTANCE result =
        ShellExecuteW(hwnd_, L"open", kProjectUrl, nullptr, nullptr, SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(result) > 32) {
        appendLog(LogLevel::Muted, "Opened the project page in the default browser.");
    } else {
        appendLog(LogLevel::Error, "Could not open the project page in a browser.");
    }
}

void Window::copyCreditValue(int id) {
    if (id == IdCreditVersion) {
        copyToClipboard(hwnd_, widen(kVersion));
        appendLog(LogLevel::Muted, "Copied the version.");
    } else {
        copyToClipboard(hwnd_, kCopyrightLine);
        appendLog(LogLevel::Muted, "Copied the copyright line.");
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void Window::copyProjectUrl() {
    copyToClipboard(hwnd_, kProjectUrl);
    urlCopiedTicks_ = 4;
    appendLog(LogLevel::Muted, "Copied the project URL.");
    InvalidateRect(hwnd_, nullptr, FALSE);
}

int Window::selectedThemeIndex(int fieldId) const {
    const auto& list = fieldId == IdStyleField ? themeStyles() : themePatterns();
    const std::string& current = fieldId == IdStyleField ? styleId_ : patternId_;
    for (size_t i = 0; i < list.size(); ++i) {
        if (list[i].id == current) return static_cast<int>(i);
    }
    return 0;
}

void Window::ensureThemeMenuWindow() {
    if (menuWindow_) return;
    static bool registered = false;
    const wchar_t* kClass = L"StatigenStudioThemeMenu";
    if (!registered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = &Window::dispatchThemeMenu;
        wc.hInstance = instance_;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kClass;
        if (!RegisterClassExW(&wc)) return;
        registered = true;
    }
    // Layered so the rounded list draws over the child edit controls it covers.
    menuWindow_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                                  kClass, L"", WS_POPUP, 0, 0, 10, 10, hwnd_, nullptr,
                                  instance_, this);
}

void Window::openThemeMenu(int fieldId) {
    if (openMenu_ == fieldId) {
        closeThemeMenu();
        return;
    }
    const bool style = fieldId == IdStyleField;
    const RectF& anchor = style ? styleChip_ : patternChip_;
    if (anchor.Width <= 0.0f) return;

    openMenu_ = fieldId;
    hoverId_ = IdNone;
    const size_t count = (style ? themeStyles() : themePatterns()).size();
    const float rowHeight = S(28);
    const float pad = S(6);
    menuSize_ = SizeF(std::max(anchor.Width, S(210)), pad * 2 + rowHeight * (float)count);

    ensureThemeMenuWindow();
    if (!menuWindow_) return;
    POINT origin{static_cast<LONG>(anchor.X), static_cast<LONG>(anchor.GetBottom() + S(6))};
    ClientToScreen(hwnd_, &origin);
    SetWindowPos(menuWindow_, HWND_TOPMOST, origin.x, origin.y, (int)menuSize_.Width,
                 (int)menuSize_.Height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    renderThemeMenu();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void Window::closeThemeMenu() {
    if (openMenu_ == 0) return;
    openMenu_ = 0;
    hoverId_ = IdNone;
    if (menuWindow_) ShowWindow(menuWindow_, SW_HIDE);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

int Window::themeMenuIndexAt(int x, int y) const {
    if (openMenu_ == 0) return -1;
    const bool style = openMenu_ == IdStyleField;
    const int count = static_cast<int>((style ? themeStyles() : themePatterns()).size());
    const float pad = S(6);
    const float rowHeight = S(28);
    const float fx = (float)x;
    const float fy = (float)y;
    if (fx < S(5) || fx > menuSize_.Width - S(5) || fy < pad) return -1;
    const int index = static_cast<int>((fy - pad) / rowHeight);
    if (index < 0 || index >= count) return -1;
    return index;
}

void Window::renderThemeMenu() {
    if (!menuWindow_ || openMenu_ == 0) return;
    const bool style = openMenu_ == IdStyleField;
    const auto& items = style ? themeStyles() : themePatterns();
    const int current = selectedThemeIndex(openMenu_);
    const float rowHeight = S(28);
    const float pad = S(6);
    const int width = (int)menuSize_.Width;
    const int height = (int)menuSize_.Height;
    if (width <= 0 || height <= 0) return;

    Bitmap buffer(width, height, PixelFormat32bppPARGB);
    Graphics g(&buffer);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.Clear(Color(0, 0, 0, 0));

    const RectF body(0.0f, 0.0f, (float)width, (float)height);
    fillRounded(g, body, S(10), Color(255, 27, 32, 42));
    strokeRounded(g, body, S(10), theme_.border);

    auto rgb = [](unsigned int value) {
        return Color(255, (value >> 16) & 0xFF, (value >> 8) & 0xFF, value & 0xFF);
    };

    const ThemeSwatch currentSwatch = themeSwatch(styleId_);

    float y = pad;
    for (size_t i = 0; i < items.size(); ++i) {
        const int id = (style ? IdStyleItem : IdPatternItem) + static_cast<int>(i);
        const RectF row(S(5), y, (float)width - S(10), rowHeight);
        const bool hovered = hoverId_ == id;
        const bool selected = static_cast<int>(i) == current;
        if (hovered) fillRounded(g, row, S(6), Color(255, 34, 40, 53));
        if (selected) {
            drawGlyph(g, kGlyphCheck, *fIconSmall_, RectF(row.X + S(5), y, S(14), rowHeight),
                      theme_.accent);
        }
        if (style) {
            // Both appearances side by side: light first, then dark.
            const ThemeSwatch swatch = themeSwatch(items[i].id);
            const float top = y + (rowHeight - S(18)) / 2;
            auto drawPalette = [&](float x, const ThemePalette& palette) {
                const RectF chip(x, top, S(20), S(18));
                fillRounded(g, chip, S(4), rgb(palette.bg));
                fillRounded(g, RectF(chip.X + S(3), chip.Y + S(3), S(4), S(12)), S(1.5f),
                            rgb(palette.accent));
                fillRounded(g, RectF(chip.X + S(10), chip.Y + S(5), S(7), S(2.5f)), S(1),
                            rgb(palette.fg));
                fillRounded(g, RectF(chip.X + S(10), chip.Y + S(10), S(7), S(1.5f)), S(0.75f),
                            rgb(palette.muted));
                strokeRounded(g, chip, S(4), rgb(palette.line));
            };
            drawPalette(row.X + S(23), swatch.light);
            drawPalette(row.X + S(46), swatch.dark);
        } else {
            // The texture drawn over the current style, in both appearances.
            const float top = y + (rowHeight - S(18)) / 2;
            const std::string& texture = items[i].id;
            // Keep the sparkline-sized swatch readable while showing the real
            // 8-64 px paper density: scale the CSS grid down into the 20 px chip.
            const float paperStep =
                std::max(S(2.0f), S(static_cast<float>(paperGridValue_)) * 0.15f);
            auto drawTexture = [&](float x, const ThemePalette& palette) {
                const RectF chip(x, top, S(20), S(18));
                fillRounded(g, chip, S(4), rgb(palette.bg));
                if (texture != "none") {
                    g.SetClip(chip);
                    // Muted rather than --line: the texture has to stay legible at 20px.
                    const Pen rule(rgb(palette.muted), S(1.0f));
                    const Pen soft(rgb(palette.muted), S(1.4f));
                    if (texture == "grid") {
                        for (float gx = chip.X; gx <= chip.GetRight(); gx += S(5))
                            g.DrawLine(&rule, gx, chip.Y, gx, chip.GetBottom());
                        for (float gy = chip.Y; gy <= chip.GetBottom(); gy += S(5))
                            g.DrawLine(&rule, chip.X, gy, chip.GetRight(), gy);
                    } else if (texture == "paper") {
                        // A squared page: fine rules at the chosen density, a
                        // heavier rule every fifth line, and the margin on the left.
                        for (float gx = chip.X; gx <= chip.GetRight(); gx += paperStep)
                            g.DrawLine(&rule, gx, chip.Y, gx, chip.GetBottom());
                        for (float gy = chip.Y; gy <= chip.GetBottom(); gy += paperStep)
                            g.DrawLine(&rule, chip.X, gy, chip.GetRight(), gy);
                        const Pen heavy(rgb(palette.muted), S(2.0f));
                        for (float gx = chip.X; gx <= chip.GetRight(); gx += paperStep * 5.0f)
                            g.DrawLine(&heavy, gx, chip.Y, gx, chip.GetBottom());
                        for (float gy = chip.Y; gy <= chip.GetBottom(); gy += paperStep * 5.0f)
                            g.DrawLine(&heavy, chip.X, gy, chip.GetRight(), gy);
                        // The margin follows the style's accent, or the classic red
                        // when that is what Studio will build with.
                        const Color accent = paperMarginId_ == "red"
                                                 ? Color(255, 198, 74, 74)
                                                 : rgb(palette.accent);
                        const Pen margin(
                            Color(200, accent.GetRed(), accent.GetGreen(), accent.GetBlue()),
                            S(1.2f));
                        g.DrawLine(&margin, chip.X + S(6), chip.Y, chip.X + S(6),
                                   chip.GetBottom());
                    } else if (texture == "composition") {
                        // College-ruled paper: evenly spaced rules and a fixed
                        // red margin line at the left.
                        const Pen ruled(Color(150, palette.accent >> 16, (palette.accent >> 8) & 0xFF,
                                             palette.accent & 0xFF),
                                        S(1.0f));
                        for (float gy = chip.Y + S(3); gy <= chip.GetBottom(); gy += S(4))
                            g.DrawLine(&ruled, chip.X, gy, chip.GetRight(), gy);
                        const Pen margin(Color(200, 198, 74, 74), S(1.2f));
                        g.DrawLine(&margin, chip.X + S(6), chip.Y, chip.X + S(6), chip.GetBottom());
                    } else if (texture == "dots") {
                        const SolidBrush dot(rgb(palette.line));
                        for (float gx = chip.X + S(1.5f); gx <= chip.GetRight(); gx += S(5))
                            for (float gy = chip.Y + S(1.5f); gy <= chip.GetBottom(); gy += S(5))
                                g.FillEllipse(&dot, gx, gy, S(1.6f), S(1.6f));
                    } else if (texture == "diagonal") {
                        for (float gx = chip.X - S(12); gx <= chip.GetRight(); gx += S(6))
                            g.DrawLine(&soft, gx, chip.GetBottom(), gx + S(12), chip.Y);
                    } else if (texture == "crosshatch") {
                        for (float gx = chip.X - S(12); gx <= chip.GetRight(); gx += S(6)) {
                            g.DrawLine(&rule, gx, chip.GetBottom(), gx + S(12), chip.Y);
                            g.DrawLine(&rule, gx, chip.Y, gx + S(12), chip.GetBottom());
                        }
                    } else if (texture == "waves") {
                        for (float gx = chip.X - S(4); gx <= chip.GetRight(); gx += S(9)) {
                            g.DrawArc(&soft, gx, chip.Y + S(3), S(8), S(8), 180, 180);
                            g.DrawArc(&soft, gx + S(4), chip.Y + S(9), S(8), S(8), 180, 180);
                        }
                    }
                    g.ResetClip();
                }
                strokeRounded(g, chip, S(4), rgb(palette.line));
            };
            drawTexture(row.X + S(23), currentSwatch.light);
            drawTexture(row.X + S(46), currentSwatch.dark);
        }
        const float textX = row.X + S(72);
        drawText(g, widen(items[i].label), *fSmall_,
                 RectF(textX, y, row.GetRight() - textX - S(8), rowHeight),
                 selected ? theme_.accent : theme_.text, Align::Near, Align::Center, false);
        y += rowHeight;
    }

    HBITMAP bitmap = nullptr;
    if (buffer.GetHBITMAP(Color(0, 0, 0, 0), &bitmap) != Ok || !bitmap) return;
    HDC dc = CreateCompatibleDC(nullptr);
    HGDIOBJ previous = SelectObject(dc, bitmap);
    POINT source{0, 0};
    SIZE size{width, height};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(menuWindow_, nullptr, nullptr, &size, dc, &source, 0, &blend, ULW_ALPHA);
    SelectObject(dc, previous);
    DeleteDC(dc);
    DeleteObject(bitmap);
}

LRESULT CALLBACK Window::dispatchThemeMenu(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    auto* self = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = reinterpret_cast<Window*>(create->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    if (!self) return DefWindowProcW(hwnd, message, wParam, lParam);
    return self->handleThemeMenu(hwnd, message, wParam, lParam);
}

LRESULT Window::handleThemeMenu(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;  // the main window keeps focus, so keys still work
        case WM_MOUSEMOVE: {
            TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&track);
            const int index = themeMenuIndexAt(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            const int base = openMenu_ == IdStyleField ? IdStyleItem : IdPatternItem;
            const int id = index < 0 ? IdNone : base + index;
            if (id != hoverId_) {
                hoverId_ = id;
                renderThemeMenu();
            }
            SetCursor(LoadCursorW(nullptr, index >= 0 ? IDC_HAND : IDC_ARROW));
            return 0;
        }
        case WM_MOUSELEAVE:
            if (hoverId_ != IdNone) {
                hoverId_ = IdNone;
                renderThemeMenu();
            }
            return 0;
        case WM_LBUTTONDOWN:
            return 0;
        case WM_LBUTTONUP: {
            const int index = themeMenuIndexAt(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            if (index >= 0) selectThemeItem(openMenu_, index);
            else closeThemeMenu();
            return 0;
        }
        case WM_RBUTTONUP:
            closeThemeMenu();
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

void Window::selectThemeItem(int fieldId, int index) {
    if (fieldId == IdStyleField) {
        const auto& list = themeStyles();
        if (index < 0 || index >= static_cast<int>(list.size())) return;
        styleId_ = list[static_cast<size_t>(index)].id;
        settings_.options.style = styleId_;
        appendLog(LogLevel::Muted, "Style: " + list[static_cast<size_t>(index)].label);
    } else {
        const auto& list = themePatterns();
        if (index < 0 || index >= static_cast<int>(list.size())) return;
        patternId_ = list[static_cast<size_t>(index)].id;
        settings_.options.pattern = patternId_;
        appendLog(LogLevel::Muted, "Pattern: " + list[static_cast<size_t>(index)].label);
    }
    openMenu_ = 0;
    hoverId_ = IdNone;
    if (menuWindow_) ShowWindow(menuWindow_, SW_HIDE);
    saveSettingsNow();
    refreshServedTheme();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void Window::togglePaperMargin() {
    paperMarginId_ = paperMarginId_ == "red" ? "accent" : "red";
    settings_.options.paperMargin = paperMarginId_;
    appendLog(LogLevel::Muted,
              paperMarginId_ == "red" ? "Paper margin: classic red"
                                       : "Paper margin: style accent");
    saveSettingsNow();
    refreshServedTheme();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void Window::refreshServedTheme() {
    if (!controller_.serving()) return;
    controller_.refreshServe(collectOptions());
    themeReloadPending_ = true;
    themeToastError_ = false;
    themeToast_ = L"Theme changed \xC2\xB7 rebuilding and reloading preview...";
    themeToastTicks_ = 20;
    appendLog(LogLevel::Muted, "Rebuilding the served site with the new theme...");
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void Window::setPaperGrid(int value) {
    if (value < 8) value = 8;
    if (value > 64) value = 64;
    if (value == paperGridValue_) return;
    paperGridValue_ = value;
    settings_.options.paperGrid = value;
    if (openMenu_ == IdPatternField) renderThemeMenu();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void Window::applyPaperGridPreset(int value) {
    if (value == paperGridValue_) return;
    setPaperGrid(value);
    settings_.options.paperGrid = paperGridValue_;
    saveSettingsNow();
    refreshServedTheme();
    appendLog(LogLevel::Muted, "Paper grid: " + std::to_string(paperGridValue_) + " px");
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void Window::setPaperGridFromX(float x) {
    const float inset = S(9);
    const float x0 = gridTrack_.X + inset;
    const float x1 = gridTrack_.GetRight() - inset;
    if (x1 <= x0) return;
    float ratio = (x - x0) / (x1 - x0);
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;
    setPaperGrid(8 + static_cast<int>(ratio * 56.0f + 0.5f));
}

void Window::finishPaperGridDrag() {
    if (!gridDragging_) return;
    gridDragging_ = false;
    settings_.options.paperGrid = paperGridValue_;
    saveSettingsNow();
    refreshServedTheme();
    appendLog(LogLevel::Muted, "Paper grid: " + std::to_string(paperGridValue_) + " px");
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void Window::openModal(Modal modal) {
    closeThemeMenu();
    modal_ = modal;
    ShowWindow(editSource_, SW_HIDE);
    ShowWindow(editOutput_, SW_HIDE);
    ShowWindow(editCopyright_, SW_HIDE);
    ShowWindow(editPort_, SW_HIDE);
    ShowWindow(editHost_, SW_HIDE);
    ShowWindow(console_, SW_HIDE);
    ShowWindow(editNewSite_, SW_HIDE);

    if (modal == Modal::NewSite) {
        ShowWindow(editNewSite_, SW_SHOW);
        layout();
        SetFocus(editNewSite_);
        SendMessageW(editNewSite_, EM_SETSEL, 0, -1);
    } else {
        layout();
    }
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void Window::closeModal() {
    modal_ = Modal::None;
    ShowWindow(editNewSite_, SW_HIDE);
    if (editSource_) ShowWindow(editSource_, SW_SHOW);
    if (editOutput_) ShowWindow(editOutput_, SW_SHOW);
    if (editCopyright_) ShowWindow(editCopyright_, SW_SHOW);
    if (editPort_) ShowWindow(editPort_, SW_SHOW);
    if (editHost_) ShowWindow(editHost_, SW_SHOW);
    if (console_) ShowWindow(console_, SW_SHOW);
    layout();
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void Window::appendLog(LogLevel level, const std::string& text) {
    if (!console_) return;
    std::string cleaned = text;
    while (!cleaned.empty() && (cleaned.back() == '\n' || cleaned.back() == '\r')) cleaned.pop_back();

    SYSTEMTIME now{};
    GetLocalTime(&now);
    wchar_t stamp[24];
    swprintf(stamp, 24, L"%02d:%02d:%02d ", now.wHour, now.wMinute, now.wSecond);
    appendStyled(stamp, RGB(96, 104, 122));
    appendStyled(widen(cleaned) + L"\r\n", consoleColor(level));
}

void Window::appendStyled(const std::wstring& text, COLORREF color) {
    if (!console_ || text.empty()) return;
    CHARRANGE end{-1, -1};
    SendMessageW(console_, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&end));
    CHARFORMAT2W format{};
    format.cbSize = sizeof(format);
    format.dwMask = CFM_COLOR;
    format.crTextColor = color;
    SendMessageW(console_, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&format));
    SendMessageW(console_, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(text.c_str()));
    SendMessageW(console_, EM_SCROLLCARET, 0, 0);
}

std::wstring Window::fieldText(HWND edit) const {
    if (!edit) return std::wstring();
    const int length = GetWindowTextLengthW(edit);
    if (length <= 0) return std::wstring();
    std::wstring buffer((size_t)length + 1, L'\0');
    GetWindowTextW(edit, buffer.data(), length + 1);
    buffer.resize((size_t)length);
    return buffer;
}

void Window::setFieldText(HWND edit, const std::string& text) {
    if (!edit) return;
    SetWindowTextW(edit, widen(text).c_str());
}

bool Window::sourceAvailable() const { return siteLooksValid(activeSource()); }

std::string Window::activeSource() const { return trim(narrow(fieldText(editSource_))); }

AppOptions Window::collectOptions() const {
    AppOptions options = settings_.options;

    const std::string source = trim(narrow(fieldText(editSource_)));
    if (!source.empty()) options.source = toUtf8(fs::absolute(toPath(source)));
    else options.source.clear();

    const std::string output = trim(narrow(fieldText(editOutput_)));
    if (!output.empty()) {
        fs::path path = toPath(output);
        if (path.is_relative() && !options.source.empty()) path = toPath(options.source) / path;
        options.outputOverride = toUtf8(fs::absolute(path));
    } else {
        options.outputOverride.clear();
    }

    const std::string host = trim(narrow(fieldText(editHost_)));
    options.host = host.empty() ? "127.0.0.1" : host;

    const int port = std::atoi(narrow(fieldText(editPort_)).c_str());
    options.port = (port > 0 && port <= 65535) ? port : 4000;
    return options;
}

void Window::rememberSite(const std::string& path) {
    if (path.empty()) return;
    auto& recents = settings_.recents;
    recents.erase(std::remove(recents.begin(), recents.end(), path), recents.end());
    recents.insert(recents.begin(), path);
    if (recents.size() > 2) recents.resize(2);
}

void Window::saveSettingsNow() {
    settings_.options = collectOptions();
    saveSettings(settings_);
}

void Window::refreshTitle() {
    if (!hwnd_) return;
    std::wstring title = L"Statigen Studio";
    if (!siteTitle_.empty()) {
        title += L" \x2014 " + widen(siteTitle_);
    } else {
        const std::string source = activeSource();
        if (!source.empty()) title += L" \x2014 " + fileNameOf(source);
    }
    SetWindowTextW(hwnd_, title.c_str());
    InvalidateRect(hwnd_, nullptr, FALSE);
}

}  // namespace sg::gui
