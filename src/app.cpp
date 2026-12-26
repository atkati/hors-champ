#include "app.h"
#include "resource.h"
#include "theme_win.h"

#include <d2d1helper.h>
#include <dwmapi.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cwchar>
#include <cwctype>
#include <iterator>
#include <utility>

namespace hc {

namespace {

constexpr wchar_t kWindowClass[] = L"HorsChampMainWindow";
constexpr wchar_t kWindowTitle[] = L"Hors-champ";
constexpr float kWindowRadius = 13.0f;
constexpr float kPxPerDip = 96.0f;

// Attributs DWM récents, définis localement pour rester compilable avec les
// SDK Windows 10 et ne pas dépendre de la version des en-têtes.
constexpr DWORD kDwmwaUseImmersiveDarkMode = 20;
constexpr DWORD kDwmwaWindowCornerPreference = 33;
constexpr DWORD kDwmwaBorderColor = 34;
constexpr DWORD kDwmColorNone = 0xFFFFFFFE;
constexpr int kDwmCornerRound = 2;

RectF Inflate(const RectF& r, float amount) {
    return RectF{r.left - amount, r.top - amount, r.right + amount, r.bottom + amount};
}

RectF Deflate(const RectF& r, float amount) {
    return Inflate(r, -amount);
}

D2D1_RECT_F ToD2D(const RectF& r) {
    return D2D1::RectF(r.left, r.top, r.right, r.bottom);
}

D2D1_ROUNDED_RECT Rounded(const RectF& r, float radius) {
    return D2D1::RoundedRect(ToD2D(r), radius, radius);
}

RectF IconBox(const RectF& button, float size) {
    const float cx = button.CenterX();
    const float cy = button.CenterY();
    return RectF{cx - size * 0.5f, cy - size * 0.5f, cx + size * 0.5f, cy + size * 0.5f};
}

} // namespace

App::App(HINSTANCE instance) : instance_(instance) {
    theme_.dark = false;
    theme_.accent = FromHex(0x0067C0);
    palette_ = MakePalette(false, FromHex(0x0067C0));
}

App::~App() {
    DiscardRenderTarget();
}

bool App::CreateDeviceIndependentResources() {
    HRESULT hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2d_.GetAddressOf());
    if (FAILED(hr) || !d2d_) {
        return false;
    }

    hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                             reinterpret_cast<IUnknown**>(dwrite_.GetAddressOf()));
    if (FAILED(hr) || !dwrite_) {
        return false;
    }

    hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                          __uuidof(IWICImagingFactory),
                          reinterpret_cast<void**>(wic_.GetAddressOf()));
    if (FAILED(hr) || !wic_) {
        return false;
    }

    D2D1_STROKE_STYLE_PROPERTIES strokeProps = D2D1::StrokeStyleProperties(
        D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
        D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_SOLID, 0.0f);
    hr = d2d_->CreateStrokeStyle(strokeProps, nullptr, 0, roundStroke_.GetAddressOf());
    if (FAILED(hr)) {
        return false;
    }

    textFamily_ = ChooseFontFamily(L"Segoe UI Variable Text", L"Segoe UI");
    displayFamily_ = ChooseFontFamily(L"Segoe UI Variable Display", L"Segoe UI");
    CreateTextFormats();
    if (!fmtHeading_ || !fmtButton_) {
        return false;
    }
    buttonLabelWidth_ = MeasureText(L"Recentrer", fmtButton_.Get());
    footerActionWidth_ = MeasureText(L"Actualiser", fmtFooter_.Get());
    return true;
}

std::wstring App::ChooseFontFamily(const wchar_t* preferred, const wchar_t* fallback) const {
    Microsoft::WRL::ComPtr<IDWriteFontCollection> collection;
    if (SUCCEEDED(dwrite_->GetSystemFontCollection(collection.GetAddressOf(), FALSE)) && collection) {
        UINT32 index = 0;
        BOOL exists = FALSE;
        if (SUCCEEDED(collection->FindFamilyName(preferred, &index, &exists)) && exists) {
            return preferred;
        }
    }
    return fallback;
}

Microsoft::WRL::ComPtr<IDWriteTextFormat> App::MakeTextFormat(
    const std::wstring& family, float size, DWRITE_FONT_WEIGHT weight,
    DWRITE_TEXT_ALIGNMENT alignment) const {
    Microsoft::WRL::ComPtr<IDWriteTextFormat> format;
    if (FAILED(dwrite_->CreateTextFormat(family.c_str(), nullptr, weight,
                                         DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                         size, L"fr-FR", format.GetAddressOf()))) {
        return nullptr;
    }
    format->SetTextAlignment(alignment);
    format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
    Microsoft::WRL::ComPtr<IDWriteInlineObject> sign;
    if (SUCCEEDED(dwrite_->CreateEllipsisTrimmingSign(format.Get(), sign.GetAddressOf()))) {
        format->SetTrimming(&trimming, sign.Get());
    }
    return format;
}

void App::CreateTextFormats() {
    fmtWordmark_ = MakeTextFormat(displayFamily_, 15.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    fmtHeading_ = MakeTextFormat(displayFamily_, 26.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    fmtSubtitle_ = MakeTextFormat(textFamily_, 13.2f, DWRITE_FONT_WEIGHT_NORMAL);
    fmtAppName_ = MakeTextFormat(textFamily_, 15.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    fmtWindowTitle_ = MakeTextFormat(textFamily_, 12.3f, DWRITE_FONT_WEIGHT_NORMAL);
    fmtMeta_ = MakeTextFormat(textFamily_, 11.8f, DWRITE_FONT_WEIGHT_NORMAL,
                              DWRITE_TEXT_ALIGNMENT_TRAILING);
    fmtButton_ = MakeTextFormat(textFamily_, 13.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    fmtFooter_ = MakeTextFormat(textFamily_, 11.3f, DWRITE_FONT_WEIGHT_NORMAL);
    fmtKeycap_ = MakeTextFormat(textFamily_, 10.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                                DWRITE_TEXT_ALIGNMENT_CENTER);
    fmtEmptyTitle_ = MakeTextFormat(displayFamily_, 18.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                                    DWRITE_TEXT_ALIGNMENT_CENTER);
    fmtEmptyBody_ = MakeTextFormat(textFamily_, 12.8f, DWRITE_FONT_WEIGHT_NORMAL,
                                   DWRITE_TEXT_ALIGNMENT_CENTER);
    fmtError_ = MakeTextFormat(textFamily_, 12.4f, DWRITE_FONT_WEIGHT_NORMAL);
    fmtLetter_ = MakeTextFormat(textFamily_, 17.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                                DWRITE_TEXT_ALIGNMENT_CENTER);
}

bool App::EnsureRenderTarget() {
    if (!hwnd_ || !d2d_) {
        return false;
    }
    RECT client{};
    if (!GetClientRect(hwnd_, &client)) {
        return false;
    }
    const UINT width = static_cast<UINT>(std::max(0L, client.right - client.left));
    const UINT height = static_cast<UINT>(std::max(0L, client.bottom - client.top));
    if (width == 0 || height == 0) {
        return false;
    }
    if (target_) {
        // La zone cliente peut changer sans WM_SIZE (calcul du cadre non
        // client) : on vérifie la taille réelle de la surface avant de peindre,
        // sinon Direct2D étire l'ancienne image dans la nouvelle fenêtre.
        const D2D1_SIZE_U surface = target_->GetPixelSize();
        if (surface.width == width && surface.height == height) {
            return true;
        }
        DiscardRenderTarget();
    }
    const float dpi = static_cast<float>(dpi_ == 0 ? 96 : dpi_);
    D2D1_RENDER_TARGET_PROPERTIES properties = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
        dpi, dpi, D2D1_RENDER_TARGET_USAGE_NONE, D2D1_FEATURE_LEVEL_DEFAULT);
    D2D1_HWND_RENDER_TARGET_PROPERTIES windowProperties = D2D1::HwndRenderTargetProperties(
        hwnd_, D2D1::SizeU(width, height), D2D1_PRESENT_OPTIONS_NONE);
    HRESULT hr = d2d_->CreateHwndRenderTarget(properties, windowProperties, target_.GetAddressOf());
    if (FAILED(hr) || !target_) {
        target_.Reset();
        return false;
    }
    target_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    target_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    for (RowVisual& row : rows_) {
        row.bitmap.Reset();
    }
    return true;
}

void App::DiscardRenderTarget() {
    for (RowVisual& row : rows_) {
        row.bitmap.Reset();
    }
    target_.Reset();
}

void App::ReloadTheme() {
    theme_ = ReadSystemTheme();
    palette_ = BuildSystemPalette(theme_);
    if (hwnd_) {
        ApplyWindowAppearance();
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void App::ApplyWindowAppearance() {
    if (!hwnd_) {
        return;
    }
    BOOL dark = theme_.dark ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd_, kDwmwaUseImmersiveDarkMode, &dark, sizeof(dark));
    const int corner = kDwmCornerRound;
    const HRESULT cornerResult =
        DwmSetWindowAttribute(hwnd_, kDwmwaWindowCornerPreference, &corner, sizeof(corner));
    if (SUCCEEDED(cornerResult)) {
        const DWORD borderNone = kDwmColorNone;
        DwmSetWindowAttribute(hwnd_, kDwmwaBorderColor, &borderNone, sizeof(borderNone));
    }
    RefreshWindowRegion();
}

void App::RefreshWindowRegion() {
    if (!hwnd_) {
        return;
    }
    if (IsZoomed(hwnd_) || IsIconic(hwnd_)) {
        return;
    }
    const int corner = kDwmCornerRound;
    const HRESULT cornerResult =
        DwmSetWindowAttribute(hwnd_, kDwmwaWindowCornerPreference, &corner, sizeof(corner));
    if (SUCCEEDED(cornerResult)) {
        // Windows 11 arrondit et ombre le cadre lui-même : pas de région.
        return;
    }
    // Windows 10 : découpe réseau pour garder les coins cohérents.
    RECT rect{};
    if (!GetWindowRect(hwnd_, &rect)) {
        return;
    }
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;
    if (width <= 0 || height <= 0) {
        return;
    }
    const int diameter = static_cast<int>(std::lround(DipsToPixels(kWindowRadius * 2.0f)));
    HRGN region = CreateRoundRectRgn(0, 0, width + 1, height + 1, diameter, diameter);
    if (region != nullptr) {
        SetWindowRgn(hwnd_, region, TRUE); // la région appartient désormais à la fenêtre
    }
}

void App::UpdateLastScanTime() {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    wchar_t buffer[32] = {};
    std::swprintf(buffer, std::size(buffer), L"%02u:%02u:%02u",
                  static_cast<unsigned>(now.wHour), static_cast<unsigned>(now.wMinute),
                  static_cast<unsigned>(now.wSecond));
    lastScanTime_ = buffer;
}

void App::Rescan(bool clearError) {
    if (clearError) {
        errorText_.clear();
    }
    if (GetCapture() == hwnd_) {
        ReleaseCapture();
    }
    pressedKind_ = ControlKind::None;
    pressedRow_ = -1;
    hoverKind_ = ControlKind::None;
    hoverRow_ = -1;
    scrollbarDragging_ = false;

    const std::vector<Monitor> monitors = EnumerateMonitors();
    primaryWorkPx_ = Rect{};
    for (const Monitor& monitor : monitors) {
        if (monitor.primary) {
            primaryWorkPx_ = monitor.work;
        }
    }
    if (!IsUsableRect(primaryWorkPx_) && !monitors.empty()) {
        primaryWorkPx_ = monitors.front().work;
    }

    std::vector<WindowEntry> found = ScanOffscreenWindows(monitors, GetCurrentProcessId(), onlyPid_);
    rows_.clear();
    rows_.reserve(found.size());
    for (WindowEntry& entry : found) {
        RowVisual visual;
        visual.entry = std::move(entry);
        rows_.push_back(std::move(visual));
    }

    UpdateLastScanTime();

    if (hwnd_) {
        const float width = ClientWidthDip();
        const float height = ClientHeightDip();
        if (width > 0.0f && height > 0.0f) {
            const ContentLayout content =
                ComputeContent(width, height, !errorText_.empty());
            const ScrollMetrics metrics =
                ComputeScroll(width, content.list, static_cast<int>(rows_.size()), scroll_);
            scroll_ = std::max(0.0f, std::min(metrics.maxScroll, scroll_));
        }
        if (focusIndex_ < 0) {
            focusIndex_ = 0;
        }
        if (focusIndex_ >= FocusCount()) {
            focusIndex_ = FocusCount() - 1;
        }
        EnsureFocusVisible();
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void App::ShowError(const std::wstring& message) {
    errorText_ = message;
    if (hwnd_) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void App::Activate(ControlKind kind, int row) {
    switch (kind) {
    case ControlKind::Refresh:
        Rescan(true);
        break;
    case ControlKind::Minimize:
        ShowWindow(hwnd_, SW_MINIMIZE);
        break;
    case ControlKind::Maximize:
        ShowWindow(hwnd_, IsZoomed(hwnd_) ? SW_RESTORE : SW_MAXIMIZE);
        InvalidateRect(hwnd_, nullptr, FALSE);
        break;
    case ControlKind::Close:
        PostMessageW(hwnd_, WM_CLOSE, 0, 0);
        break;
    case ControlKind::RowAction:
        ActivateRow(row);
        break;
    default:
        break;
    }
}

void App::ActivateRow(int row) {
    if (row < 0 || row >= static_cast<int>(rows_.size())) {
        return;
    }
    const HWND target = rows_[static_cast<size_t>(row)].entry.hwnd;
    const DWORD pid = rows_[static_cast<size_t>(row)].entry.pid;
    const std::wstring appName = rows_[static_cast<size_t>(row)].entry.appName;

    errorText_.clear();
    DWORD windowsError = 0;
    const MoveStatus status = MoveWindowToPrimary(target, pid, primaryWorkPx_, &windowsError);

    if (status == MoveStatus::Ok) {
        // Le bouton qui avait le focus disparaît : on ramène le focus sur
        // « Actualiser » pour qu'une pression sur Entrée ne déplace pas la
        // fenêtre suivante par inadvertance.
        focusIndex_ = 0;
        Rescan(false);
        // L'utilitaire reste ouvert derrière la fenêtre récupérée : on rend
        // immédiatement celle-ci visible et active pour montrer le résultat.
        SetForegroundWindow(target);
        return;
    }

    std::wstring message;
    if (status == MoveStatus::WindowGone) {
        message = L"Cette fenêtre n’existe plus. La liste a été actualisée.";
        focusIndex_ = 0;
    } else if (status == MoveStatus::AccessDenied) {
        message = L"Accès refusé pour « " + appName +
                  L" ». Fermez Hors-champ, puis relancez-le en administrateur.";
    } else if (windowsError != 0) {
        message = L"Impossible de déplacer « " + appName + L" » (erreur Windows " +
                  std::to_wstring(windowsError) + L").";
    } else {
        message = L"« " + appName + L" » a refusé de rester sur l’écran principal.";
    }
    Rescan(false);
    ShowError(message);
}

float App::PixelsToDips(int pixels, UINT dpi) {
    return static_cast<float>(pixels) * kPxPerDip / static_cast<float>(dpi == 0 ? 96 : dpi);
}

float App::DipsToPixels(float dip) const {
    return dip * static_cast<float>(dpi_ == 0 ? 96 : dpi_) / kPxPerDip;
}

float App::ClientWidthDip() const {
    if (!hwnd_) {
        return 0.0f;
    }
    RECT rect{};
    if (!GetClientRect(hwnd_, &rect)) {
        return 0.0f;
    }
    return PixelsToDips(rect.right - rect.left, dpi_);
}

float App::ClientHeightDip() const {
    if (!hwnd_) {
        return 0.0f;
    }
    RECT rect{};
    if (!GetClientRect(hwnd_, &rect)) {
        return 0.0f;
    }
    return PixelsToDips(rect.bottom - rect.top, dpi_);
}

App::Hit App::HitTest(float x, float y) const {
    Hit hit;
    const float width = ClientWidthDip();
    const float height = ClientHeightDip();
    if (width <= 0.0f || height <= 0.0f) {
        return hit;
    }

    const ChromeLayout chrome = ComputeChrome(width);
    if (chrome.refresh.Contains(x, y)) {
        hit.kind = ControlKind::Refresh;
        return hit;
    }
    if (chrome.minimize.Contains(x, y)) {
        hit.kind = ControlKind::Minimize;
        return hit;
    }
    if (chrome.maximize.Contains(x, y)) {
        hit.kind = ControlKind::Maximize;
        return hit;
    }
    if (chrome.close.Contains(x, y)) {
        hit.kind = ControlKind::Close;
        return hit;
    }

    const ContentLayout content =
        ComputeContent(width, height, !errorText_.empty());
    const ScrollMetrics metrics =
        ComputeScroll(width, content.list, static_cast<int>(rows_.size()), scroll_);
    if (metrics.visible && metrics.hitArea.Contains(x, y)) {
        hit.kind = ControlKind::ScrollbarThumb;
        return hit;
    }

    if (y < content.list.top || y >= content.list.bottom) {
        return hit;
    }
    for (int i = 0; i < static_cast<int>(rows_.size()); ++i) {
        const float rowTop = content.list.top - scroll_ +
                             static_cast<float>(i) * (kRowH + kRowGap);
        if (rowTop + kRowH <= content.list.top - 1.0f) {
            continue;
        }
        if (rowTop >= content.list.bottom) {
            break;
        }
        const RowLayout row = ComputeRowLayout(width, rowTop);
        if (row.button.Contains(x, y)) {
            hit.kind = ControlKind::RowAction;
            hit.row = i;
            return hit;
        }
    }
    return hit;
}

void App::UpdateHover(float x, float y) {
    const Hit hit = HitTest(x, y);
    if (hit.kind != hoverKind_ || hit.row != hoverRow_) {
        hoverKind_ = hit.kind;
        hoverRow_ = hit.row;
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void App::TrackMouseLeave() {
    if (!mouseTracking_) {
        TRACKMOUSEEVENT event{};
        event.cbSize = sizeof(event);
        event.dwFlags = TME_LEAVE;
        event.hwndTrack = hwnd_;
        if (TrackMouseEvent(&event)) {
            mouseTracking_ = true;
        }
    }
}

void App::ScrollBy(float delta) {
    const float width = ClientWidthDip();
    const float height = ClientHeightDip();
    if (width <= 0.0f || height <= 0.0f) {
        return;
    }
    const ContentLayout content =
        ComputeContent(width, height, !errorText_.empty());
    const ScrollMetrics metrics =
        ComputeScroll(width, content.list, static_cast<int>(rows_.size()), scroll_);
    const float next = std::max(0.0f, std::min(metrics.maxScroll, scroll_ + delta));
    if (next != scroll_) {
        scroll_ = next;
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

int App::FocusCount() const {
    return static_cast<int>(rows_.size()) + 4;
}

int App::FocusRow(int index) const {
    if (index >= 1 && index <= static_cast<int>(rows_.size())) {
        return index - 1;
    }
    return -1;
}

App::ControlKind App::FocusKind(int index) const {
    const int n = static_cast<int>(rows_.size());
    if (index == 0) {
        return ControlKind::Refresh;
    }
    if (index >= 1 && index <= n) {
        return ControlKind::RowAction;
    }
    if (index == n + 1) {
        return ControlKind::Minimize;
    }
    if (index == n + 2) {
        return ControlKind::Maximize;
    }
    if (index == n + 3) {
        return ControlKind::Close;
    }
    return ControlKind::None;
}

int App::FocusIndexFor(ControlKind kind, int row) const {
    const int n = static_cast<int>(rows_.size());
    switch (kind) {
    case ControlKind::Refresh:
        return 0;
    case ControlKind::RowAction:
        return 1 + row;
    case ControlKind::Minimize:
        return n + 1;
    case ControlKind::Maximize:
        return n + 2;
    case ControlKind::Close:
        return n + 3;
    default:
        return -1;
    }
}

void App::EnsureFocusVisible() {
    const int row = FocusRow(focusIndex_);
    if (row < 0) {
        return;
    }
    const float width = ClientWidthDip();
    const float height = ClientHeightDip();
    if (width <= 0.0f || height <= 0.0f) {
        return;
    }
    const ContentLayout content =
        ComputeContent(width, height, !errorText_.empty());
    const ScrollMetrics metrics =
        ComputeScroll(width, content.list, static_cast<int>(rows_.size()), scroll_);
    const float rowTop = content.list.top - scroll_ +
                         static_cast<float>(row) * (kRowH + kRowGap);
    const float rowBottom = rowTop + kRowH;
    if (rowTop < content.list.top) {
        scroll_ -= content.list.top - rowTop;
    } else if (rowBottom > content.list.bottom) {
        scroll_ += rowBottom - content.list.bottom;
    }
    scroll_ = std::max(0.0f, std::min(metrics.maxScroll, scroll_));
}

void App::MoveFocus(int delta) {
    const int count = FocusCount();
    if (count <= 0) {
        return;
    }
    if (focusIndex_ < 0 || focusIndex_ >= count) {
        focusIndex_ = 0;
    }
    focusIndex_ = (focusIndex_ + delta + count) % count;
    showFocus_ = true;
    EnsureFocusVisible();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::MoveRowFocus(int delta) {
    const int count = static_cast<int>(rows_.size());
    if (count == 0) {
        return;
    }
    int row = FocusRow(focusIndex_);
    if (row < 0) {
        row = delta >= 0 ? 0 : count - 1;
    } else {
        row = std::max(0, std::min(count - 1, row + delta));
    }
    focusIndex_ = 1 + row;
    showFocus_ = true;
    EnsureFocusVisible();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> App::MakeBrush(const Color& color, float opacity) const {
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
    if (!target_) {
        return brush;
    }
    const float alpha = std::max(0.0f, std::min(1.0f, opacity));
    target_->CreateSolidColorBrush(D2D1::ColorF(color.r, color.g, color.b, alpha),
                                   brush.GetAddressOf());
    return brush;
}

void App::FillRounded(const RectF& rect, float radius, const Color& color, float opacity) const {
    if (!target_ || rect.Width() <= 0.0f || rect.Height() <= 0.0f) {
        return;
    }
    const auto brush = MakeBrush(color, opacity);
    const D2D1_ROUNDED_RECT rounded = Rounded(rect, radius);
    if (brush) {
        target_->FillRoundedRectangle(&rounded, brush.Get());
    }
}

void App::StrokeRounded(const RectF& rect, float radius, const Color& color, float width,
                        float opacity) const {
    if (!target_ || rect.Width() <= 0.0f || rect.Height() <= 0.0f) {
        return;
    }
    const auto brush = MakeBrush(color, opacity);
    const D2D1_ROUNDED_RECT rounded = Rounded(rect, radius);
    if (brush) {
        target_->DrawRoundedRectangle(&rounded, brush.Get(), width, roundStroke_.Get());
    }
}

void App::DrawTextInRect(const std::wstring& text, IDWriteTextFormat* format, const RectF& rect,
                         const Color& color, float opacity) const {
    if (!target_ || format == nullptr || text.empty() || rect.Width() <= 0.5f ||
        rect.Height() <= 0.5f) {
        return;
    }
    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
    if (FAILED(dwrite_->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), format,
                                         rect.Width(), rect.Height(), layout.GetAddressOf()))) {
        return;
    }
    const auto brush = MakeBrush(color, opacity);
    if (brush) {
        target_->DrawTextLayout(D2D1::Point2F(rect.left, rect.top), layout.Get(), brush.Get(),
                                D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
}

float App::MeasureText(const std::wstring& text, IDWriteTextFormat* format) const {
    if (!dwrite_ || format == nullptr) {
        return 0.0f;
    }
    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
    if (FAILED(dwrite_->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), format,
                                         4096.0f, 512.0f, layout.GetAddressOf()))) {
        return 0.0f;
    }
    DWRITE_TEXT_METRICS metrics{};
    if (FAILED(layout->GetMetrics(&metrics))) {
        return 0.0f;
    }
    return metrics.widthIncludingTrailingWhitespace;
}

void App::DrawLogo(const RectF& box) const {
    if (!target_) {
        return;
    }
    const float s = box.Width() / 28.0f;
    const auto R = [&](float l, float t, float r, float b) {
        return RectF{box.left + l * s, box.top + t * s, box.left + r * s, box.top + b * s};
    };
    StrokeRounded(R(3.0f, 9.0f, 23.0f, 23.0f), 4.0f * s, palette_.text, 1.8f * s);
    FillRounded(R(16.5f, 3.5f, 26.0f, 15.0f), 3.2f * s, palette_.accentText);
    StrokeRounded(R(16.5f, 3.5f, 26.0f, 15.0f), 3.2f * s, palette_.bg, 2.2f * s);
}

void App::DrawRefreshIcon(const RectF& box, const Color& color) const {
    if (!target_) {
        return;
    }
    const auto brush = MakeBrush(color);
    if (!brush) {
        return;
    }
    const float s = box.Width() / 16.0f;
    const auto P = [&](float x, float y) {
        return D2D1::Point2F(box.left + x * s, box.top + y * s);
    };
    const float cx = 8.0f;
    const float cy = 8.0f;
    const float radius = 5.35f;
    const float startAngle = -1.04719755f; // -60 degrés (haut droit)
    const float endAngle = startAngle + 5.23598776f; // +300 degrés (haut gauche)
    const D2D1_POINT_2F start = P(cx + std::cos(startAngle) * radius,
                                  cy + std::sin(startAngle) * radius);
    const D2D1_POINT_2F end = P(cx + std::cos(endAngle) * radius,
                                cy + std::sin(endAngle) * radius);

    Microsoft::WRL::ComPtr<ID2D1PathGeometry> arcPath;
    if (FAILED(d2d_->CreatePathGeometry(arcPath.GetAddressOf()))) {
        return;
    }
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(arcPath->Open(sink.GetAddressOf()))) {
        return;
    }
    sink->BeginFigure(start, D2D1_FIGURE_BEGIN_HOLLOW);
    D2D1_ARC_SEGMENT arc = D2D1::ArcSegment(end, D2D1::SizeF(radius * s, radius * s), 0.0f,
                                            D2D1_SWEEP_DIRECTION_CLOCKWISE,
                                            D2D1_ARC_SIZE_LARGE);
    sink->AddArc(&arc);
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    if (SUCCEEDED(sink->Close())) {
        target_->DrawGeometry(arcPath.Get(), brush.Get(), 1.55f * s, roundStroke_.Get());
    }

    // Pointe de flèche tangente au départ de l'arc, dans le sens horaire.
    const float cosA = std::cos(startAngle);
    const float sinA = std::sin(startAngle);
    const float tangentX = -sinA;
    const float tangentY = cosA;
    const float radialX = cosA;
    const float radialY = sinA;
    const D2D1_POINT_2F base = P(cx + cosA * radius - tangentX * 1.7f,
                                 cy + sinA * radius - tangentY * 1.7f);
    const D2D1_POINT_2F tip = P(cx + cosA * radius + tangentX * 2.9f,
                                cy + sinA * radius + tangentY * 2.9f);
    const D2D1_POINT_2F wing1 = P((base.x - box.left) / s + radialX * 2.45f,
                                  (base.y - box.top) / s + radialY * 2.45f);
    const D2D1_POINT_2F wing2 = P((base.x - box.left) / s - radialX * 2.45f,
                                  (base.y - box.top) / s - radialY * 2.45f);

    Microsoft::WRL::ComPtr<ID2D1PathGeometry> arrowPath;
    if (FAILED(d2d_->CreatePathGeometry(arrowPath.GetAddressOf()))) {
        return;
    }
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> arrowSink;
    if (FAILED(arrowPath->Open(arrowSink.GetAddressOf()))) {
        return;
    }
    arrowSink->BeginFigure(tip, D2D1_FIGURE_BEGIN_FILLED);
    arrowSink->AddLine(wing1);
    arrowSink->AddLine(wing2);
    arrowSink->EndFigure(D2D1_FIGURE_END_CLOSED);
    if (SUCCEEDED(arrowSink->Close())) {
        target_->FillGeometry(arrowPath.Get(), brush.Get());
    }
}

void App::DrawMinimizeIcon(const RectF& box, const Color& color) const {
    const float cx = box.CenterX();
    const float cy = box.CenterY();
    FillRounded(RectF{cx - 5.0f, cy - 0.8f, cx + 5.0f, cy + 0.8f}, 0.8f, color);
}

void App::DrawMaximizeIcon(const RectF& box, const Color& color) const {
    const float cx = box.CenterX();
    const float cy = box.CenterY();
    if (hwnd_ && IsZoomed(hwnd_)) {
        const Color clear = palette_.bg;
        StrokeRounded(RectF{cx - 3.5f, cy - 5.5f, cx + 5.5f, cy + 3.5f}, 1.4f, color, 1.25f);
        FillRounded(RectF{cx - 5.5f, cy - 3.5f, cx + 3.5f, cy + 5.5f}, 1.1f, clear);
        StrokeRounded(RectF{cx - 5.5f, cy - 3.5f, cx + 3.5f, cy + 5.5f}, 1.4f, color, 1.3f);
    } else {
        StrokeRounded(RectF{cx - 5.0f, cy - 5.0f, cx + 5.0f, cy + 5.0f}, 1.6f, color, 1.35f);
    }
}

void App::DrawCloseIcon(const RectF& box, const Color& color) const {
    const auto brush = MakeBrush(color);
    if (!brush) {
        return;
    }
    const float cx = box.CenterX();
    const float cy = box.CenterY();
    const float d = 4.5f;
    target_->DrawLine(D2D1::Point2F(cx - d, cy - d), D2D1::Point2F(cx + d, cy + d), brush.Get(),
                      1.5f, roundStroke_.Get());
    target_->DrawLine(D2D1::Point2F(cx + d, cy - d), D2D1::Point2F(cx - d, cy + d), brush.Get(),
                      1.5f, roundStroke_.Get());
}

void App::DrawReturnIcon(const RectF& box, const Color& color) const {
    if (!target_) {
        return;
    }
    const auto brush = MakeBrush(color);
    if (!brush) {
        return;
    }
    const float s = box.Width() / 16.0f;
    const auto P = [&](float x, float y) {
        return D2D1::Point2F(box.left + x * s, box.top + y * s);
    };
    Microsoft::WRL::ComPtr<ID2D1PathGeometry> path;
    if (FAILED(d2d_->CreatePathGeometry(path.GetAddressOf()))) {
        return;
    }
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(path->Open(sink.GetAddressOf()))) {
        return;
    }
    sink->BeginFigure(P(12.4f, 3.0f), D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddLine(P(12.4f, 8.5f));
    D2D1_QUADRATIC_BEZIER_SEGMENT curve =
        D2D1::QuadraticBezierSegment(P(12.4f, 11.5f), P(9.4f, 11.5f));
    sink->AddQuadraticBezier(&curve);
    sink->AddLine(P(4.8f, 11.5f));
    sink->EndFigure(D2D1_FIGURE_END_OPEN);

    sink->BeginFigure(P(7.7f, 8.6f), D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddLine(P(4.8f, 11.5f));
    sink->AddLine(P(7.7f, 14.4f));
    sink->EndFigure(D2D1_FIGURE_END_OPEN);

    if (SUCCEEDED(sink->Close())) {
        target_->DrawGeometry(path.Get(), brush.Get(), 1.65f * s, roundStroke_.Get());
    }
}

void App::DrawWarningIcon(const RectF& box, const Color& color) const {
    if (!target_) {
        return;
    }
    const auto brush = MakeBrush(color);
    if (!brush) {
        return;
    }
    const float s = box.Width() / 16.0f;
    const D2D1_POINT_2F center = D2D1::Point2F(box.CenterX(), box.CenterY());
    D2D1_ELLIPSE ellipse = D2D1::Ellipse(center, 6.6f * s, 6.6f * s);
    target_->DrawEllipse(&ellipse, brush.Get(), 1.4f * s, roundStroke_.Get());
    target_->DrawLine(D2D1::Point2F(center.x, center.y - 3.4f * s),
                      D2D1::Point2F(center.x, center.y + 0.7f * s), brush.Get(), 1.6f * s,
                      roundStroke_.Get());
    D2D1_ELLIPSE dot = D2D1::Ellipse(D2D1::Point2F(center.x, center.y + 3.4f * s), 1.05f * s,
                                     1.05f * s);
    target_->FillEllipse(&dot, brush.Get());
}

void App::DrawRowIcon(int index, const RectF& box) {
    if (index < 0 || index >= static_cast<int>(rows_.size())) {
        return;
    }
    RowVisual& row = rows_[static_cast<size_t>(index)];
    if (!row.bitmap && row.entry.icon != nullptr && wic_ && target_) {
        Microsoft::WRL::ComPtr<IWICBitmap> wicBitmap;
        HRESULT hic = wic_->CreateBitmapFromHICON(row.entry.icon, wicBitmap.GetAddressOf());
        if (SUCCEEDED(hic) && wicBitmap) {
            // HwndRenderTarget attend du BGRA prémultiplié : on convertit
            // explicitement le bitmap WIC issu du HICON (souvent en alpha droit).
            Microsoft::WRL::ComPtr<IWICFormatConverter> converter;
            HRESULT hconv = wic_->CreateFormatConverter(converter.GetAddressOf());
            if (SUCCEEDED(hconv) && converter) {
                hconv = converter->Initialize(wicBitmap.Get(), GUID_WICPixelFormat32bppPBGRA,
                                              WICBitmapDitherTypeNone, nullptr, 0.0f,
                                              WICBitmapPaletteTypeCustom);
            }
            if (SUCCEEDED(hconv) && converter) {
                target_->CreateBitmapFromWicBitmap(converter.Get(), nullptr,
                                                   row.bitmap.GetAddressOf());
            }
        }
    }
    if (row.bitmap) {
        target_->DrawBitmap(row.bitmap.Get(), ToD2D(box), 1.0f,
                            D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        return;
    }

    FillRounded(box, 10.0f, palette_.iconBack);
    wchar_t letter = L'?';
    for (const wchar_t ch : row.entry.appName) {
        if (!iswspace(ch)) {
            letter = static_cast<wchar_t>(towupper(ch));
            break;
        }
    }
    const std::wstring text(1, letter);
    DrawTextInRect(text, fmtLetter_.Get(), box, palette_.iconInk);
}

void App::DrawEmptyIllustration(float centerX, float centerY) const {
    const RectF display{centerX - 66.0f, centerY - 84.0f, centerX + 66.0f, centerY - 4.0f};
    FillRounded(display, 11.0f, palette_.emptyFill);
    StrokeRounded(display, 11.0f, palette_.emptyLine, 1.5f);

    StrokeRounded(RectF{centerX - 47.0f, centerY - 61.0f, centerX - 5.0f, centerY - 35.0f},
                  6.0f, palette_.emptyLine, 1.4f);
    StrokeRounded(RectF{centerX - 47.0f, centerY - 30.0f, centerX - 9.0f, centerY - 13.0f},
                  5.0f, palette_.emptyLine, 1.4f);

    const RectF accent{centerX + 7.0f, centerY - 57.0f, centerX + 51.0f, centerY - 13.0f};
    FillRounded(accent, 8.0f, palette_.accentText);
    FillRounded(RectF{accent.left + 9.0f, accent.top + 9.0f, accent.left + 29.0f,
                      accent.top + 12.5f},
                1.75f, palette_.bg, 0.78f);
    FillRounded(RectF{accent.left + 9.0f, accent.top + 18.0f, accent.left + 35.0f,
                      accent.top + 21.0f},
                1.5f, palette_.bg, 0.45f);
    FillRounded(RectF{accent.left + 9.0f, accent.top + 26.0f, accent.left + 24.0f,
                      accent.top + 29.0f},
                1.5f, palette_.bg, 0.45f);

    FillRounded(RectF{centerX - 6.0f, centerY - 2.0f, centerX + 6.0f, centerY + 4.0f}, 2.5f,
                palette_.emptyLine);
    FillRounded(RectF{centerX - 23.0f, centerY + 4.0f, centerX + 23.0f, centerY + 7.0f}, 1.5f,
                palette_.emptyLine);
}

void App::PaintTitlebar(const ChromeLayout& chrome) {
    DrawLogo(chrome.logo);
    DrawTextInRect(L"Hors-champ", fmtWordmark_.Get(), chrome.wordmark, palette_.text);

    auto paintButton = [&](const RectF& button, ControlKind kind, const Color& idleGlyph,
                           const Color& hoverFill, const Color& hoverGlyph) {
        const bool hot = (hoverKind_ == kind) || (pressedKind_ == kind);
        if (hot) {
            FillRounded(button, 8.0f, hoverFill);
        }
        const Color glyph = hot ? hoverGlyph : idleGlyph;
        const RectF icon = IconBox(button, 16.0f);
        switch (kind) {
        case ControlKind::Refresh:
            DrawRefreshIcon(icon, glyph);
            break;
        case ControlKind::Minimize:
            DrawMinimizeIcon(icon, glyph);
            break;
        case ControlKind::Maximize:
            DrawMaximizeIcon(icon, glyph);
            break;
        case ControlKind::Close:
            DrawCloseIcon(icon, glyph);
            break;
        default:
            break;
        }
        if (showFocus_ && focusIndex_ == FocusIndexFor(kind, -1)) {
            StrokeRounded(Deflate(button, 1.5f), 9.0f, palette_.focusRing, 1.8f);
        }
    };

    paintButton(chrome.refresh, ControlKind::Refresh, palette_.titlebarGlyph,
                palette_.titlebarHoverFill, palette_.titlebarHoverGlyph);
    paintButton(chrome.minimize, ControlKind::Minimize, palette_.titlebarGlyph,
                palette_.titlebarHoverFill, palette_.titlebarHoverGlyph);
    paintButton(chrome.maximize, ControlKind::Maximize, palette_.titlebarGlyph,
                palette_.titlebarHoverFill, palette_.titlebarHoverGlyph);
    paintButton(chrome.close, ControlKind::Close, palette_.titlebarGlyph, palette_.closeHover,
                palette_.onCloseHover);
}

void App::PaintErrorBanner(const ContentLayout& content) {
    FillRounded(content.errorBanner, 10.0f, palette_.errorFill);
    StrokeRounded(content.errorBanner, 10.0f, palette_.errorBorder, 1.0f);
    const RectF icon{content.errorBanner.left + 14.0f,
                     content.errorBanner.CenterY() - 8.0f,
                     content.errorBanner.left + 30.0f,
                     content.errorBanner.CenterY() + 8.0f};
    DrawWarningIcon(icon, palette_.errorText);
    const RectF textRect{content.errorBanner.left + 40.0f, content.errorBanner.top,
                         content.errorBanner.right - 14.0f, content.errorBanner.bottom};
    DrawTextInRect(errorText_, fmtError_.Get(), textRect, palette_.errorText);
}

void App::PaintRow(float widthDip, int index, float rowTop, int focusIndex) {
    if (index < 0 || index >= static_cast<int>(rows_.size())) {
        return;
    }
    RowVisual& row = rows_[static_cast<size_t>(index)];
    const RowLayout layout = ComputeRowLayout(widthDip, rowTop);

    FillRounded(layout.row, 14.0f, palette_.surface);
    StrokeRounded(layout.row, 14.0f, palette_.border, 1.0f);

    DrawRowIcon(index, layout.icon);
    DrawTextInRect(row.entry.appName, fmtAppName_.Get(), layout.name, palette_.text);

    std::wstring secondary = row.entry.title;
    if (secondary.empty() ||
        CompareStringOrdinal(row.entry.appName.c_str(), -1, secondary.c_str(), -1, TRUE) ==
            CSTR_EQUAL) {
        secondary = L"Fenêtre de l’application";
    }
    DrawTextInRect(secondary, fmtWindowTitle_.Get(), layout.title, palette_.muted);
    DrawTextInRect(row.entry.meta, fmtMeta_.Get(), layout.meta, palette_.muted);

    const bool hovered = hoverKind_ == ControlKind::RowAction && hoverRow_ == index;
    const bool pressed = pressedKind_ == ControlKind::RowAction && pressedRow_ == index;
    const Color fill = pressed ? palette_.buttonPressed
                               : (hovered ? palette_.buttonHover : palette_.buttonFill);
    FillRounded(layout.button, 10.0f, fill);

    const float contentWidth = 16.0f + 6.0f + buttonLabelWidth_;
    const float startX = layout.button.CenterX() - contentWidth * 0.5f;
    const float nudge = pressed ? 1.0f : 0.0f;
    const RectF iconBox{startX, layout.button.CenterY() - 8.0f + nudge, startX + 16.0f,
                        layout.button.CenterY() + 8.0f + nudge};
    DrawReturnIcon(iconBox, palette_.onAccent);
    const RectF labelRect{startX + 22.0f, layout.button.top + nudge,
                          startX + 22.0f + buttonLabelWidth_ + 4.0f,
                          layout.button.bottom + nudge};
    DrawTextInRect(L"Recentrer", fmtButton_.Get(), labelRect, palette_.onAccent);

    if (showFocus_ && focusIndex == FocusIndexFor(ControlKind::RowAction, index)) {
        StrokeRounded(Inflate(layout.button, 3.0f), 12.0f, palette_.focusRing, 2.0f);
    }
}

void App::PaintEmptyState(float widthDip, const ContentLayout& content) {
    const float centerX = (widthDip - kScrollGutter) * 0.5f;
    // Composition centrée entre la barre de titre et le pied de fenêtre :
    // l'état vide n'a pas de titre en haut, pour éviter toute répétition.
    const float centerY = (kTitlebarH + content.list.bottom) * 0.5f;
    DrawEmptyIllustration(centerX, centerY);

    const RectF titleRect{kPadX, centerY + 26.0f, widthDip - kPadX, centerY + 54.0f};
    const RectF bodyRect{kPadX, centerY + 58.0f, widthDip - kPadX, centerY + 82.0f};
    DrawTextInRect(L"Tout est à sa place.", fmtEmptyTitle_.Get(), titleRect, palette_.text);
    DrawTextInRect(L"Aucune fenêtre hors écran n’a été trouvée.", fmtEmptyBody_.Get(), bodyRect,
                   palette_.muted);
}

void App::PaintFooter(const ContentLayout& content) {
    const std::wstring left = L"Vérifié à " + lastScanTime_;
    DrawTextInRect(left, fmtFooter_.Get(), content.footerLeft, palette_.muted);

    const float keycapWidth = 26.0f;
    const float gap = 6.0f;
    const float total = keycapWidth + gap + footerActionWidth_ + 6.0f;
    const float startX = content.footerRight.right - total;
    const RectF keycap{startX, content.footerRight.top, startX + keycapWidth,
                       content.footerRight.bottom};
    FillRounded(keycap, 5.0f, palette_.keycapFill);
    StrokeRounded(keycap, 5.0f, palette_.keycapBorder, 1.0f);
    DrawTextInRect(L"F5", fmtKeycap_.Get(), keycap, palette_.muted);

    const RectF action{startX + keycapWidth + gap, content.footerRight.top,
                       content.footerRight.right, content.footerRight.bottom};
    DrawTextInRect(L"Actualiser", fmtFooter_.Get(), action, palette_.muted);
}

void App::PaintScrollbar(float widthDip, const ContentLayout& content) {
    const ScrollMetrics metrics =
        ComputeScroll(widthDip, content.list, static_cast<int>(rows_.size()), scroll_);
    if (!metrics.visible) {
        return;
    }
    const bool highlighted = scrollbarDragging_ || hoverKind_ == ControlKind::ScrollbarThumb;
    FillRounded(metrics.thumb, 2.0f, highlighted ? palette_.scrollbarThumbHover
                                                  : palette_.scrollbarThumb);
}

void App::PaintContent(float widthDip, float heightDip, const ContentLayout& content) {
    const int count = static_cast<int>(rows_.size());
    if (count > 0) {
        const std::wstring number = std::to_wstring(count);
        const std::wstring suffix =
            count == 1 ? L" fenêtre hors écran" : L" fenêtres hors écran";
        const float numberWidth = MeasureText(number, fmtHeading_.Get());
        RectF numberRect{content.heading.left, content.heading.top,
                         content.heading.left + numberWidth + 2.0f, content.heading.bottom};
        DrawTextInRect(number, fmtHeading_.Get(), numberRect, palette_.accentText);
        RectF suffixRect{content.heading.left + numberWidth, content.heading.top,
                         content.heading.right, content.heading.bottom};
        DrawTextInRect(suffix, fmtHeading_.Get(), suffixRect, palette_.text);
        const std::wstring subtitle =
            count == 1 ? L"Récupérez-la sur votre écran principal en un clic."
                       : L"Récupérez-les sur votre écran principal en un clic.";
        DrawTextInRect(subtitle, fmtSubtitle_.Get(), content.subtitle, palette_.muted);
    }

    if (!errorText_.empty()) {
        PaintErrorBanner(content);
    }

    const float listTop = std::max(0.0f, content.list.top);
    const float listBottom = std::min(heightDip, content.list.bottom);
    target_->PushAxisAlignedClip(D2D1::RectF(0.0f, listTop, widthDip, listBottom),
                                 D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    const int focus = showFocus_ ? focusIndex_ : -1;
    for (int i = 0; i < count; ++i) {
        const float rowTop = content.list.top - scroll_ +
                             static_cast<float>(i) * (kRowH + kRowGap);
        if (rowTop + kRowH <= content.list.top) {
            continue;
        }
        if (rowTop >= content.list.bottom) {
            break;
        }
        PaintRow(widthDip, i, rowTop, focus);
    }
    target_->PopAxisAlignedClip();

    if (count == 0) {
        PaintEmptyState(widthDip, content);
    } else {
        PaintScrollbar(widthDip, content);
    }
    PaintFooter(content);
}

void App::Paint() {
    if (!target_) {
        return;
    }
    const float width = ClientWidthDip();
    const float height = ClientHeightDip();
    if (width <= 0.0f || height <= 0.0f) {
        return;
    }

    target_->SetTransform(D2D1::Matrix3x2F::Identity());
    target_->Clear(D2D1::ColorF(palette_.bg.r, palette_.bg.g, palette_.bg.b, 1.0f));

    const ChromeLayout chrome = ComputeChrome(width);
    PaintTitlebar(chrome);

    const ContentLayout content =
        ComputeContent(width, height, !errorText_.empty());
    PaintContent(width, height, content);

    StrokeRounded(RectF{0.5f, 0.5f, width - 0.5f, height - 0.5f},
                  IsZoomed(hwnd_) ? 0.0f : kWindowRadius, palette_.border, 1.0f);
}

LRESULT App::OnPaint() {
    PAINTSTRUCT paint{};
    HDC dc = BeginPaint(hwnd_, &paint);
    if (!EnsureRenderTarget()) {
        RECT rect{};
        GetClientRect(hwnd_, &rect);
        FillRect(dc, &rect, GetSysColorBrush(COLOR_WINDOW));
        EndPaint(hwnd_, &paint);
        return 0;
    }

    target_->BeginDraw();
    target_->SetTransform(D2D1::Matrix3x2F::Identity());
    Paint();
    const HRESULT hr = target_->EndDraw();
    EndPaint(hwnd_, &paint);

    if (hr == D2DERR_RECREATE_TARGET) {
        DiscardRenderTarget();
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
    return 0;
}

LRESULT App::OnNcCalcSize(WPARAM wParam, LPARAM lParam) {
    if (wParam == TRUE) {
        // Toute la fenêtre est zone cliente ; le cadre est dessiné par Direct2D.
        // La taille cliente a pu changer sans WM_SIZE : on planifie un rendu.
        if (hwnd_ != nullptr) {
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;
    }
    return DefWindowProcW(hwnd_, WM_NCCALCSIZE, wParam, lParam);
}

LRESULT App::OnGetMinMaxInfo(MINMAXINFO* info) {
    if (info == nullptr) {
        return 0;
    }
    info->ptMinTrackSize.x = MulDiv(static_cast<int>(kMinWindowW), static_cast<int>(dpi_), 96);
    info->ptMinTrackSize.y = MulDiv(static_cast<int>(kMinWindowH), static_cast<int>(dpi_), 96);

    HMONITOR monitor = MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST);
    MONITORINFO monitorInfo{};
    monitorInfo.cbSize = sizeof(monitorInfo);
    if (monitor != nullptr && GetMonitorInfoW(monitor, &monitorInfo)) {
        const RECT& screen = monitorInfo.rcMonitor;
        const RECT& work = monitorInfo.rcWork;
        info->ptMaxPosition.x = work.left - screen.left;
        info->ptMaxPosition.y = work.top - screen.top;
        info->ptMaxSize.x = work.right - work.left;
        info->ptMaxSize.y = work.bottom - work.top;
        info->ptMaxTrackSize.x = screen.right - screen.left;
        info->ptMaxTrackSize.y = screen.bottom - screen.top;
    }
    return 0;
}

LRESULT App::OnNcHitTest(LPARAM lParam) {
    POINT point{static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam))};
    ScreenToClient(hwnd_, &point);
    RECT client{};
    GetClientRect(hwnd_, &client);
    if (!IsZoomed(hwnd_)) {
        const int border = std::max(4, MulDiv(7, static_cast<int>(dpi_), 96));
        const bool left = point.x >= 0 && point.x < border;
        const bool right = point.x < client.right && point.x >= client.right - border;
        const bool top = point.y >= 0 && point.y < border;
        const bool bottom = point.y < client.bottom && point.y >= client.bottom - border;
        if (top && left) {
            return HTTOPLEFT;
        }
        if (top && right) {
            return HTTOPRIGHT;
        }
        if (bottom && left) {
            return HTBOTTOMLEFT;
        }
        if (bottom && right) {
            return HTBOTTOMRIGHT;
        }
        if (left) {
            return HTLEFT;
        }
        if (right) {
            return HTRIGHT;
        }
        if (top) {
            return HTTOP;
        }
        if (bottom) {
            return HTBOTTOM;
        }
    }
    return HTCLIENT;
}

LRESULT App::OnMouseMove(float x, float y) {
    TrackMouseLeave();
    if (scrollbarDragging_ && GetCapture() == hwnd_) {
        const float width = ClientWidthDip();
        const float height = ClientHeightDip();
        const ContentLayout content =
            ComputeContent(width, height, !errorText_.empty());
        const ScrollMetrics metrics =
            ComputeScroll(width, content.list, static_cast<int>(rows_.size()),
                          scrollDragStartScroll_);
        const float trackRange = metrics.track.Height() - metrics.thumb.Height();
        if (trackRange > 0.0f && metrics.maxScroll > 0.0f) {
            const float delta = y - scrollDragStartY_;
            const float thumbTop = scrollDragStartThumbTop_ + delta;
            const float position = (thumbTop - metrics.track.top) / trackRange;
            scroll_ = std::max(0.0f, std::min(metrics.maxScroll, position * metrics.maxScroll));
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;
    }
    UpdateHover(x, y);
    return 0;
}

LRESULT App::OnLeftButtonDown(float x, float y) {
    UpdateHover(x, y);
    const Hit hit = HitTest(x, y);
    const float width = ClientWidthDip();
    const float height = ClientHeightDip();
    const ContentLayout content =
        ComputeContent(width, height, !errorText_.empty());

    if (hit.kind == ControlKind::ScrollbarThumb) {
        const ScrollMetrics metrics =
            ComputeScroll(width, content.list, static_cast<int>(rows_.size()), scroll_);
        if (metrics.visible && metrics.thumb.Contains(x, y)) {
            scrollbarDragging_ = true;
            scrollDragStartY_ = y;
            scrollDragStartScroll_ = scroll_;
            scrollDragStartThumbTop_ = metrics.thumb.top;
            SetCapture(hwnd_);
            InvalidateRect(hwnd_, nullptr, FALSE);
        } else if (metrics.visible) {
            const float page = std::max(kRowH, content.list.Height() - kRowH);
            ScrollBy(y < metrics.thumb.top ? -page : page);
        }
        return 0;
    }

    if (hit.kind != ControlKind::None) {
        pressedKind_ = hit.kind;
        pressedRow_ = hit.row;
        SetFocus(hwnd_);
        focusIndex_ = FocusIndexFor(hit.kind, hit.row);
        showFocus_ = false;
        SetCapture(hwnd_);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    }

    if (x >= 0.0f && x < width && y >= 0.0f && y < kTitlebarH) {
        ReleaseCapture();
        SendMessageW(hwnd_, WM_NCLBUTTONDOWN, HTCAPTION, 0);
        return 0;
    }

    showFocus_ = false;
    InvalidateRect(hwnd_, nullptr, FALSE);
    return 0;
}

LRESULT App::OnLeftButtonUp(float x, float y) {
    const ControlKind pressed = pressedKind_;
    const int pressedRowIndex = pressedRow_;
    pressedKind_ = ControlKind::None;
    pressedRow_ = -1;
    const bool wasDragging = scrollbarDragging_;
    scrollbarDragging_ = false;

    Hit hit = HitTest(x, y);
    const bool hadCapture = GetCapture() == hwnd_;
    if (hadCapture) {
        ReleaseCapture();
    }
    if (wasDragging) {
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    }
    if (pressed != ControlKind::None && hit.kind == pressed && hit.row == pressedRowIndex) {
        Activate(pressed, pressedRowIndex);
    }
    if (hwnd_ != nullptr) {
        UpdateHover(x, y);
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
    return 0;
}

LRESULT App::OnLeftButtonDoubleClick(float x, float y) {
    UpdateHover(x, y);
    const Hit hit = HitTest(x, y);
    if (hit.kind == ControlKind::None && y >= 0.0f && y < kTitlebarH) {
        showFocus_ = false;
        ShowWindow(hwnd_, IsZoomed(hwnd_) ? SW_RESTORE : SW_MAXIMIZE);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    }
    if (hit.kind != ControlKind::None) {
        return OnLeftButtonDown(x, y);
    }
    return 0;
}

LRESULT App::OnMouseWheel(short delta) {
    const float width = ClientWidthDip();
    const float height = ClientHeightDip();
    if (width <= 0.0f || height <= 0.0f) {
        return 0;
    }
    const ContentLayout content =
        ComputeContent(width, height, !errorText_.empty());
    const ScrollMetrics metrics =
        ComputeScroll(width, content.list, static_cast<int>(rows_.size()), scroll_);
    if (!metrics.visible) {
        return 0;
    }
    const float steps = static_cast<float>(delta) / 120.0f;
    ScrollBy(-steps * 62.0f);
    return 0;
}

LRESULT App::OnKeyDown(WPARAM key, LPARAM lParam) {
    const bool repeated = (lParam & (1LL << 30)) != 0;
    if (key == VK_F5) {
        if (!repeated) {
            Rescan(true);
        }
        return 0;
    }
    if (key == VK_TAB) {
        const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        MoveFocus(shift ? -1 : 1);
        return 0;
    }
    if (key == VK_UP || key == VK_DOWN) {
        const int delta = key == VK_DOWN ? 1 : -1;
        if (!rows_.empty()) {
            if (focusIndex_ == 0) {
                if (delta > 0) {
                    MoveRowFocus(1);
                }
            } else if (FocusRow(focusIndex_) >= 0) {
                MoveRowFocus(delta);
            }
        }
        return 0;
    }
    if (key == VK_HOME || key == VK_END) {
        if (!rows_.empty()) {
            focusIndex_ = key == VK_HOME ? 1 : static_cast<int>(rows_.size());
            showFocus_ = true;
            EnsureFocusVisible();
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;
    }
    if (key == VK_PRIOR || key == VK_NEXT) {
        const float width = ClientWidthDip();
        const float height = ClientHeightDip();
        const ContentLayout content =
            ComputeContent(width, height, !errorText_.empty());
        const float page = std::max(60.0f, content.list.Height() - kRowH);
        ScrollBy(key == VK_PRIOR ? -page : page);
        return 0;
    }
    if (key == VK_RETURN || key == VK_SPACE) {
        if (!repeated && showFocus_) {
            const ControlKind kind = FocusKind(focusIndex_);
            if (kind != ControlKind::None) {
                Activate(kind, FocusRow(focusIndex_));
            }
        }
        return 0;
    }
    if (key == VK_ESCAPE) {
        if (!errorText_.empty()) {
            errorText_.clear();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
    }
    return DefWindowProcW(hwnd_, WM_KEYDOWN, key, lParam);
}

LRESULT App::HandleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_NCCREATE:
        return TRUE;
    case WM_CREATE:
        return 0;
    case WM_NCDESTROY: {
        HWND destroyed = hwnd_;
        hwnd_ = nullptr;
        return DefWindowProcW(destroyed, message, wParam, lParam);
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        return OnPaint();
    case WM_SIZE: {
        const UINT width = LOWORD(lParam);
        const UINT height = HIWORD(lParam);
        if (wParam != SIZE_MINIMIZED && width > 0 && height > 0) {
            // Recréer la cible après chaque changement de taille évite de
            // conserver une ancienne surface étirée par Direct2D.
            DiscardRenderTarget();
            const float widthDip = ClientWidthDip();
            const float heightDip = ClientHeightDip();
            if (widthDip > 0.0f && heightDip > 0.0f) {
                const ContentLayout content = ComputeContent(widthDip, heightDip, !errorText_.empty());
                const ScrollMetrics metrics =
                    ComputeScroll(widthDip, content.list, static_cast<int>(rows_.size()), scroll_);
                scroll_ = std::max(0.0f, std::min(metrics.maxScroll, scroll_));
            }
            RefreshWindowRegion();
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;
    }
    case WM_DPICHANGED: {
        dpi_ = HIWORD(wParam);
        const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
        if (suggested != nullptr) {
            SetWindowPos(hwnd_, nullptr, suggested->left, suggested->top,
                         suggested->right - suggested->left, suggested->bottom - suggested->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
        DiscardRenderTarget();
        ApplyWindowAppearance();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    }
    case WM_GETMINMAXINFO:
        return OnGetMinMaxInfo(reinterpret_cast<MINMAXINFO*>(lParam));
    case WM_NCCALCSIZE:
        return OnNcCalcSize(wParam, lParam);
    case WM_NCACTIVATE:
        return TRUE;
    case WM_NCPAINT:
        return 0;
    case WM_NCHITTEST:
        return OnNcHitTest(lParam);
    case WM_SETCURSOR: {
        if (LOWORD(lParam) == HTCLIENT) {
            POINT point{};
            GetCursorPos(&point);
            ScreenToClient(hwnd_, &point);
            const Hit hit = HitTest(PixelsToDips(point.x, dpi_), PixelsToDips(point.y, dpi_));
            if (hit.kind == ControlKind::Refresh || hit.kind == ControlKind::Minimize ||
                hit.kind == ControlKind::Maximize || hit.kind == ControlKind::Close ||
                hit.kind == ControlKind::RowAction) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
        }
        return DefWindowProcW(hwnd_, message, wParam, lParam);
    }
    case WM_MOUSEMOVE:
        return OnMouseMove(PixelsToDips(static_cast<short>(LOWORD(lParam)), dpi_),
                           PixelsToDips(static_cast<short>(HIWORD(lParam)), dpi_));
    case WM_MOUSELEAVE:
        mouseTracking_ = false;
        if (hoverKind_ != ControlKind::None) {
            hoverKind_ = ControlKind::None;
            hoverRow_ = -1;
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;
    case WM_LBUTTONDOWN:
        return OnLeftButtonDown(PixelsToDips(static_cast<short>(LOWORD(lParam)), dpi_),
                                PixelsToDips(static_cast<short>(HIWORD(lParam)), dpi_));
    case WM_LBUTTONUP:
        return OnLeftButtonUp(PixelsToDips(static_cast<short>(LOWORD(lParam)), dpi_),
                              PixelsToDips(static_cast<short>(HIWORD(lParam)), dpi_));
    case WM_LBUTTONDBLCLK:
        return OnLeftButtonDoubleClick(PixelsToDips(static_cast<short>(LOWORD(lParam)), dpi_),
                                       PixelsToDips(static_cast<short>(HIWORD(lParam)), dpi_));
    case WM_CAPTURECHANGED:
        if (reinterpret_cast<HWND>(lParam) != hwnd_) {
            pressedKind_ = ControlKind::None;
            pressedRow_ = -1;
            scrollbarDragging_ = false;
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;
    case WM_MOUSEWHEEL:
        return OnMouseWheel(static_cast<short>(HIWORD(wParam)));
    case WM_KEYDOWN:
        return OnKeyDown(wParam, lParam);
    case WM_ACTIVATE:
        if (LOWORD(wParam) != WA_INACTIVE && hwnd_ != nullptr) {
            Rescan(true);
        }
        return 0;
    case WM_SETTINGCHANGE:
    case WM_THEMECHANGED:
    case WM_SYSCOLORCHANGE:
    case 0x0320: // WM_DWMCOLORIZATIONCOLORCHANGED
        ReloadTheme();
        if (message == WM_SETTINGCHANGE && wParam == SPI_SETWORKAREA) {
            Rescan(false);
        }
        return 0;
    case WM_DISPLAYCHANGE:
        Rescan(false);
        RefreshWindowRegion();
        return 0;
    case WM_CLOSE:
        DestroyWindow(hwnd_);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(hwnd_, message, wParam, lParam);
    }
}

LRESULT CALLBACK App::WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    App* app = nullptr;
    if (message == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        app = static_cast<App*>(create->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
        app->hwnd_ = hwnd;
    } else {
        app = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (app != nullptr) {
        return app->HandleMessage(message, wParam, lParam);
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

bool App::Initialize() {
    wchar_t onlyPidText[32] = {};
    const DWORD onlyPidLength =
        GetEnvironmentVariableW(L"HORSCHAMP_ONLY_PID", onlyPidText, static_cast<DWORD>(std::size(onlyPidText)));
    if (onlyPidLength > 0 && onlyPidLength < std::size(onlyPidText)) {
        wchar_t* end = nullptr;
        const unsigned long parsed = std::wcstoul(onlyPidText, &end, 10);
        if (end != nullptr && *end == L'\0' && parsed != 0) {
            onlyPid_ = static_cast<DWORD>(parsed);
        }
    }

    theme_ = ReadSystemTheme();
    palette_ = BuildSystemPalette(theme_);

    if (!CreateDeviceIndependentResources()) {
        return false;
    }

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    windowClass.lpfnWndProc = &App::WindowProc;
    windowClass.cbWndExtra = 0;
    windowClass.hInstance = instance_;
    windowClass.hIcon = LoadIconW(instance_, MAKEINTRESOURCEW(IDI_APP_ICON));
    windowClass.hIconSm = windowClass.hIcon;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground = nullptr;
    windowClass.lpszMenuName = nullptr;
    windowClass.lpszClassName = kWindowClass;
    if (RegisterClassExW(&windowClass) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    const std::vector<Monitor> monitors = EnumerateMonitors();
    Rect primaryWork{};
    for (const Monitor& monitor : monitors) {
        if (monitor.primary) {
            primaryWork = monitor.work;
        }
    }
    if (!IsUsableRect(primaryWork) && !monitors.empty()) {
        primaryWork = monitors.front().work;
    }
    if (!IsUsableRect(primaryWork)) {
        primaryWork = Rect{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    }
    primaryWorkPx_ = primaryWork;

    const UINT initialDpi = GetDpiForSystem();
    const float scale = static_cast<float>(initialDpi == 0 ? 96 : initialDpi) / kPxPerDip;
    const int desiredWidth = static_cast<int>(std::lround(kInitialW * scale));
    const int desiredHeight = static_cast<int>(std::lround(kInitialH * scale));
    const int margin = static_cast<int>(std::lround(16.0f * scale));
    const int availableWidth = static_cast<int>(primaryWork.right - primaryWork.left) - margin * 2;
    const int availableHeight = static_cast<int>(primaryWork.bottom - primaryWork.top) - margin * 2;
    const int windowWidth = std::max(320, std::min(desiredWidth, availableWidth));
    const int windowHeight = std::max(300, std::min(desiredHeight, availableHeight));
    const int windowX = static_cast<int>(primaryWork.left) +
                        (static_cast<int>(primaryWork.right - primaryWork.left) - windowWidth) / 2;
    const int windowY = static_cast<int>(primaryWork.top) +
                        (static_cast<int>(primaryWork.bottom - primaryWork.top) - windowHeight) / 2;

    hwnd_ = CreateWindowExW(WS_EX_APPWINDOW, kWindowClass, kWindowTitle, WS_OVERLAPPEDWINDOW,
                            windowX, windowY, windowWidth, windowHeight, nullptr, nullptr,
                            instance_, this);
    if (hwnd_ == nullptr) {
        return false;
    }
    dpi_ = GetDpiForWindow(hwnd_);
    if (dpi_ == 0) {
        dpi_ = 96;
    }

    // Recalcule la taille et la position avec le DPI réel de l'écran primaire.
    const float realScale = static_cast<float>(dpi_) / kPxPerDip;
    const int realDesiredWidth = static_cast<int>(std::lround(kInitialW * realScale));
    const int realDesiredHeight = static_cast<int>(std::lround(kInitialH * realScale));
    const int realMargin = static_cast<int>(std::lround(16.0f * realScale));
    const int realAvailableWidth =
        static_cast<int>(primaryWork.right - primaryWork.left) - realMargin * 2;
    const int realAvailableHeight =
        static_cast<int>(primaryWork.bottom - primaryWork.top) - realMargin * 2;
    const int realWidth = std::max(320, std::min(realDesiredWidth, realAvailableWidth));
    const int realHeight = std::max(300, std::min(realDesiredHeight, realAvailableHeight));
    const int realX = static_cast<int>(primaryWork.left) +
                      (static_cast<int>(primaryWork.right - primaryWork.left) - realWidth) / 2;
    const int realY = static_cast<int>(primaryWork.top) +
                      (static_cast<int>(primaryWork.bottom - primaryWork.top) - realHeight) / 2;
    SetWindowPos(hwnd_, nullptr, realX, realY, realWidth, realHeight,
                 SWP_NOZORDER | SWP_NOACTIVATE);

    ApplyWindowAppearance();
    Rescan(true);
    return true;
}

int App::Run(int /*showCommand*/) {
    ShowWindow(hwnd_, SW_SHOWNORMAL);
    UpdateWindow(hwnd_);

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return static_cast<int>(message.wParam);
}

} // namespace hc
