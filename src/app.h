#pragma once

#include "geometry.h"
#include "layout.h"
#include "scanner.h"
#include "theme.h"

#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <cstdint>
#include <string>
#include <vector>

namespace hc {

class App {
public:
    explicit App(HINSTANCE instance);
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    bool Initialize();
    int Run(int showCommand);

private:
    enum class ControlKind {
        None,
        Refresh,
        Minimize,
        Maximize,
        Close,
        RowAction,
        ScrollbarThumb,
    };

    struct RowVisual {
        WindowEntry entry;
        Microsoft::WRL::ComPtr<ID2D1Bitmap> bitmap;
    };

    struct Hit {
        ControlKind kind = ControlKind::None;
        int row = -1;
    };

    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT message, WPARAM wParam, LPARAM lParam);

    bool CreateDeviceIndependentResources();
    bool EnsureRenderTarget();
    void DiscardRenderTarget();
    void ReloadTheme();
    void ApplyWindowAppearance();
    void RefreshWindowRegion();

    std::wstring ChooseFontFamily(const wchar_t* preferred, const wchar_t* fallback) const;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> MakeTextFormat(
        const std::wstring& family, float size, DWRITE_FONT_WEIGHT weight,
        DWRITE_TEXT_ALIGNMENT alignment = DWRITE_TEXT_ALIGNMENT_LEADING) const;
    void CreateTextFormats();

    void Rescan(bool clearError);
    void UpdateLastScanTime();
    void Activate(ControlKind kind, int row);
    void ActivateRow(int row);
    void ShowError(const std::wstring& message);

    float ClientWidthDip() const;
    float ClientHeightDip() const;
    float DipsToPixels(float dip) const;
    static float PixelsToDips(int pixels, UINT dpi);
    Hit HitTest(float x, float y) const;
    void UpdateHover(float x, float y);
    void TrackMouseLeave();
    void ScrollBy(float delta);
    void EnsureFocusVisible();
    int FocusCount() const;
    int FocusRow(int index) const;
    ControlKind FocusKind(int index) const;
    int FocusIndexFor(ControlKind kind, int row) const;
    void MoveFocus(int delta);
    void MoveRowFocus(int delta);

    void Paint();
    void PaintTitlebar(const ChromeLayout& chrome);
    void PaintContent(float widthDip, float heightDip, const ContentLayout& content);
    void PaintRow(float widthDip, int index, float rowTop, int focusIndex);
    void PaintEmptyState(float widthDip, const ContentLayout& content);
    void PaintErrorBanner(const ContentLayout& content);
    void PaintFooter(const ContentLayout& content);
    void PaintScrollbar(float widthDip, const ContentLayout& content);

    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> MakeBrush(const Color& color, float opacity = 1.0f) const;
    void FillRounded(const RectF& rect, float radius, const Color& color, float opacity = 1.0f) const;
    void StrokeRounded(const RectF& rect, float radius, const Color& color, float width,
                       float opacity = 1.0f) const;
    void DrawTextInRect(const std::wstring& text, IDWriteTextFormat* format, const RectF& rect,
                        const Color& color, float opacity = 1.0f) const;
    float MeasureText(const std::wstring& text, IDWriteTextFormat* format) const;

    void DrawLogo(const RectF& box) const;
    void DrawRefreshIcon(const RectF& box, const Color& color) const;
    void DrawMinimizeIcon(const RectF& box, const Color& color) const;
    void DrawMaximizeIcon(const RectF& box, const Color& color) const;
    void DrawCloseIcon(const RectF& box, const Color& color) const;
    void DrawReturnIcon(const RectF& box, const Color& color) const;
    void DrawWarningIcon(const RectF& box, const Color& color) const;
    void DrawRowIcon(int index, const RectF& box);
    void DrawEmptyIllustration(float centerX, float centerY) const;

    LRESULT OnPaint();
    LRESULT OnNcCalcSize(WPARAM wParam, LPARAM lParam);
    LRESULT OnGetMinMaxInfo(MINMAXINFO* info);
    LRESULT OnNcHitTest(LPARAM lParam);
    LRESULT OnMouseMove(float x, float y);
    LRESULT OnLeftButtonDown(float x, float y);
    LRESULT OnLeftButtonUp(float x, float y);
    LRESULT OnLeftButtonDoubleClick(float x, float y);
    LRESULT OnMouseWheel(short delta);
    LRESULT OnKeyDown(WPARAM key, LPARAM lParam);

    HINSTANCE instance_ = nullptr;
    HWND hwnd_ = nullptr;
    UINT dpi_ = 96;

    Microsoft::WRL::ComPtr<ID2D1Factory> d2d_;
    Microsoft::WRL::ComPtr<ID2D1HwndRenderTarget> target_;
    Microsoft::WRL::ComPtr<ID2D1StrokeStyle> roundStroke_;
    Microsoft::WRL::ComPtr<IDWriteFactory> dwrite_;
    Microsoft::WRL::ComPtr<IWICImagingFactory> wic_;

    std::wstring textFamily_;
    std::wstring displayFamily_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtWordmark_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtHeading_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtSubtitle_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtAppName_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtWindowTitle_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtMeta_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtButton_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtFooter_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtKeycap_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtEmptyTitle_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtEmptyBody_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtError_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtLetter_;

    float buttonLabelWidth_ = 0.0f;
    float footerActionWidth_ = 0.0f;

    ThemeState theme_;
    Palette palette_;
    std::vector<RowVisual> rows_;
    Rect primaryWorkPx_;

    std::wstring errorText_;
    std::wstring lastScanTime_ = L"--:--:--";
    float scroll_ = 0.0f;

    bool scrollbarDragging_ = false;
    float scrollDragStartY_ = 0.0f;
    float scrollDragStartScroll_ = 0.0f;
    float scrollDragStartThumbTop_ = 0.0f;

    bool mouseTracking_ = false;
    ControlKind hoverKind_ = ControlKind::None;
    int hoverRow_ = -1;
    ControlKind pressedKind_ = ControlKind::None;
    int pressedRow_ = -1;

    int focusIndex_ = 0;
    bool showFocus_ = false;
    DWORD onlyPid_ = 0;
};

} // namespace hc
