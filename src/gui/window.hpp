#pragma once

#include <windows.h>
#include <gdiplus.h>

#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "controller.hpp"
#include "theme.hpp"

namespace sg::gui {

class Window {
public:
    explicit Window(HINSTANCE instance);
    ~Window();

    bool create(int showCommand);
    HWND hwnd() const { return hwnd_; }

    // Handles application shortcuts before the dialog manager sees the key.
    bool handleAccelerator(const MSG& message);

private:
    enum class Modal { None, About, NewSite };

    enum Id : int {
        IdNone = 0,
        IdSource = 100,
        IdBrowseSource,
        IdRecent1,
        IdRecent2,
        IdDrafts,
        IdMinify,
        IdLinks,
        IdOutput,
        IdCopyright,
        IdBuild,
        IdPort,
        IdHost,
        IdWatch,
        IdServe,
        IdOpenBrowser,
        IdNewSite,
        IdHelp,
        IdClear,
        IdCopy,
        IdOpenFolder,
        IdModalBackdrop,
        IdModalBrowse,
        IdModalCreate,
        IdModalCancel,
        IdModalClose,
        IdModalCopyCli,
        IdModalOpenFolder,
        IdModalWebsite,
        IdModalCopyUrl,
        IdStyleField,
        IdPatternField,
        IdPaperMarginField,
        IdPaperGridTrack,
        IdPaperGrid16,
        IdPaperGrid24,
        IdPaperGrid32,
        IdPaperGrid48,
        IdStyleItem,  // + index into themeStyles()
        IdPatternItem = IdStyleItem + 64,
        IdCreditVersion,
        IdCreditCopyright,
    };

    static LRESULT CALLBACK dispatch(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT handle(UINT message, WPARAM wParam, LPARAM lParam);

    void createFonts();
    void createChildren();
    void applySettings();
    void layout();
    void paint(HDC target);

    void paintHeader(Gdiplus::Graphics& g);
    void paintSidebar(Gdiplus::Graphics& g);
    void paintConsole(Gdiplus::Graphics& g);
    void paintStatusBar(Gdiplus::Graphics& g);
    void paintModal(Gdiplus::Graphics& g);

    void drawCard(Gdiplus::Graphics& g, const Gdiplus::RectF& rect);
    void drawAppMark(Gdiplus::Graphics& g, const Gdiplus::RectF& rect);
    void drawSectionLabel(Gdiplus::Graphics& g, float x, float y, float width, const wchar_t* label);
    void drawField(Gdiplus::Graphics& g, const Gdiplus::RectF& rect, bool focused);
    void drawCheckRow(Gdiplus::Graphics& g, int id, const Gdiplus::RectF& rect,
                      const wchar_t* label, bool checked);
    void drawButton(Gdiplus::Graphics& g, int id, const Gdiplus::RectF& rect, const wchar_t* label,
                    wchar_t icon, bool primary, bool enabled);
    void drawIconButton(Gdiplus::Graphics& g, int id, const Gdiplus::RectF& rect, wchar_t icon,
                        bool enabled = true);

    void addHit(int id, const Gdiplus::RectF& rect, bool enabled = true);
    int hitTest(POINT point) const;
    void click(int id);

    void doBuild();
    void doServeToggle();
    bool startServer(const AppOptions& options, bool restart = false);
    void restartServeForPathChange();
    void doOpenBrowser();
    void doOpenOutput();
    void doBrowseSource();
    void doBrowseOutput();
    void doBrowseNewSite();
    void doCreateSite();
    void doClearLog();
    void doCopyLog();
    void doCopyCliCommand();
    void openProjectUrl();
    void copyProjectUrl();
    static LRESULT CALLBACK dispatchThemeMenu(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT handleThemeMenu(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    void ensureThemeMenuWindow();
    void renderThemeMenu();
    int themeMenuIndexAt(int x, int y) const;
    void openThemeMenu(int fieldId);
    void closeThemeMenu();
    void selectThemeItem(int fieldId, int index);
    void togglePaperMargin();
    void refreshServedTheme();
    void setPaperGrid(int value);
    void applyPaperGridPreset(int value);
    void setPaperGridFromX(float x);
    void finishPaperGridDrag();
    int selectedThemeIndex(int fieldId) const;
    void copyCreditValue(int id);
    void saveCopyright();
    void loadCopyrightField(const std::string& source);

    void openModal(Modal modal);
    void closeModal();
    void onBuildDone(BuildOutcome outcome);
    void onListening(int port);

    void appendLog(LogLevel level, const std::string& text);
    void appendStyled(const std::wstring& text, COLORREF color);

    std::wstring fieldText(HWND edit) const;
    void setFieldText(HWND edit, const std::string& text);
    bool sourceAvailable() const;
    AppOptions collectOptions() const;
    void rememberSite(const std::string& path);
    void saveSettingsNow();
    void refreshTitle();
    std::string activeSource() const;

    float S(float value) const { return value * scale_; }

    HINSTANCE instance_ = nullptr;
    HWND hwnd_ = nullptr;
    HWND editSource_ = nullptr;
    HWND editOutput_ = nullptr;
    HWND editCopyright_ = nullptr;
    HWND editPort_ = nullptr;
    HWND editHost_ = nullptr;
    HWND editNewSite_ = nullptr;
    HWND console_ = nullptr;
    HWND editLicence_ = nullptr;
    HFONT uiFont_ = nullptr;
    HFONT monoFont_ = nullptr;
    HBRUSH inputBrush_ = nullptr;
    HMODULE richEditLib_ = nullptr;
    HICON icon_ = nullptr;
    std::unique_ptr<Gdiplus::Bitmap> logoBitmap_;

    sg::ui::Theme theme_;
    float scale_ = 1.0f;
    Gdiplus::FontFamily* uiFamily_ = nullptr;
    Gdiplus::FontFamily* iconFamily_ = nullptr;
    std::unique_ptr<Gdiplus::Font> fLogo_;
    std::unique_ptr<Gdiplus::Font> fTitle_;
    std::unique_ptr<Gdiplus::Font> fSubtitle_;
    std::unique_ptr<Gdiplus::Font> fSection_;
    std::unique_ptr<Gdiplus::Font> fBody_;
    std::unique_ptr<Gdiplus::Font> fBodyStrong_;
    std::unique_ptr<Gdiplus::Font> fSmall_;
    std::unique_ptr<Gdiplus::Font> fButton_;
    std::unique_ptr<Gdiplus::Font> fIcon_;
    std::unique_ptr<Gdiplus::Font> fIconSmall_;
    std::unique_ptr<Gdiplus::Font> fModalTitle_;

    Settings settings_;
    BuildOutcome lastBuild_;
    Controller controller_;
    std::thread buildThread_;
    bool building_ = false;
    bool ready_ = false;
    bool servingUi_ = false;
    int boundPort_ = 0;
    std::string serveUrl_;
    std::string servedSource_;
    std::string servedOutput_;
    std::string outputDir_;
    std::string siteTitle_;
    std::string styleId_ = "default";
    std::string patternId_ = "none";
    std::string paperMarginId_ = "accent";
    int paperGridValue_ = 24;
    bool gridDragging_ = false;
    int openMenu_ = 0;  // IdStyleField / IdPatternField while a list is dropped down
    HWND menuWindow_ = nullptr;
    Gdiplus::SizeF menuSize_;
    std::string loadedCopyright_;
    std::string copyrightSource_;

    Modal modal_ = Modal::None;
    int hoverId_ = IdNone;
    int pressedId_ = IdNone;
    int urlCopiedTicks_ = 0;  // ticks left showing the copy confirmation
    std::wstring themeToast_;
    int themeToastTicks_ = 0;
    bool themeToastError_ = false;
    bool themeReloadPending_ = false;
    bool trackingMouse_ = false;

    Gdiplus::RectF rcHeader_;
    Gdiplus::RectF rcSidebar_;
    Gdiplus::RectF rcConsolePanel_;
    Gdiplus::RectF rcStatusBar_;
    Gdiplus::RectF btnHelp_;
    Gdiplus::RectF btnNewSite_;
    Gdiplus::RectF versionChip_;
    Gdiplus::RectF styleChip_;
    Gdiplus::RectF patternChip_;
    Gdiplus::RectF marginChip_;
    Gdiplus::RectF gridLabel_;
    Gdiplus::RectF gridTrack_;
    Gdiplus::RectF licenceBox_;
    Gdiplus::RectF cardWorkspace_;
    Gdiplus::RectF cardBuild_;
    Gdiplus::RectF cardServe_;
    Gdiplus::RectF sourceField_;
    Gdiplus::RectF recentRects_[2];
    Gdiplus::RectF optDrafts_;
    Gdiplus::RectF optMinify_;
    Gdiplus::RectF optLinks_;
    Gdiplus::RectF outputField_;
    Gdiplus::RectF outputHint_;
    Gdiplus::RectF copyrightField_;
    Gdiplus::RectF copyrightHint_;
    Gdiplus::RectF buildButton_;
    Gdiplus::RectF portField_;
    Gdiplus::RectF hostField_;
    Gdiplus::RectF optWatch_;
    Gdiplus::RectF serveButton_;
    Gdiplus::RectF openButton_;
    Gdiplus::RectF serveStatus_;
    Gdiplus::RectF consoleToolbar_;
    Gdiplus::RectF consoleChip_;
    Gdiplus::RectF clearButton_;
    Gdiplus::RectF copyButton_;
    Gdiplus::RectF openFolderButton_;
    Gdiplus::RectF consoleEditRect_;
    Gdiplus::RectF modalPanel_;
    Gdiplus::RectF modalField_;
    Gdiplus::RectF modalHint_;
    Gdiplus::RectF modalPrimary_;
    Gdiplus::RectF modalSecondary_;
    Gdiplus::RectF modalTertiary_;
    Gdiplus::RectF modalClose_;

    std::vector<std::pair<int, Gdiplus::RectF>> hits_;
};

}  // namespace sg::gui
