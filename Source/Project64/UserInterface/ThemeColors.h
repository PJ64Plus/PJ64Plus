#pragma once

#include <commctrl.h>
#include <windows.h>

// Shared Win32-GDI palette for Shell64 dialogs. No GDI+ or Direct2D needed.
namespace Shell64Theme
{
const COLORREF Background = RGB(0x0B, 0x0F, 0x13);
const COLORREF Surface = RGB(0x15, 0x1D, 0x23);
const COLORREF MenuSurface = RGB(0x10, 0x16, 0x1B);
const COLORREF Border = RGB(0x2D, 0x34, 0x38);
const COLORREF Accent = RGB(0x35, 0xBD, 0xA9);
const COLORREF Selection = RGB(0x20, 0x2B, 0x34);
const COLORREF Text = RGB(0xDC, 0xE4, 0xE6);
const COLORREF Muted = RGB(0x8C, 0x99, 0x9E);

inline HBRUSH BackgroundBrush(void)
{
    static HBRUSH Brush = ::CreateSolidBrush(Background);
    return Brush;
}

inline HBRUSH SurfaceBrush(void)
{
    static HBRUSH Brush = ::CreateSolidBrush(Surface);
    return Brush;
}

inline HBRUSH MenuSurfaceBrush(void)
{
    static HBRUSH Brush = ::CreateSolidBrush(MenuSurface);
    return Brush;
}

inline HBRUSH BorderBrush(void)
{
    static HBRUSH Brush = ::CreateSolidBrush(Border);
    return Brush;
}

inline HBRUSH AccentBrush(void)
{
    static HBRUSH Brush = ::CreateSolidBrush(Accent);
    return Brush;
}

// Map a WM_CTLCOLOR* message to the theme palette.
inline LRESULT CtlColor(HDC hdc, bool EditControl = false)
{
    if (hdc != nullptr)
    {
        ::SetTextColor(hdc, Text);
        // Edit controls paint their own background from the returned brush;
        // TRANSPARENT would leave the native white client visible.
        ::SetBkMode(hdc, EditControl ? OPAQUE : TRANSPARENT);
        ::SetBkColor(hdc, EditControl ? Surface : Background);
    }
    return (LRESULT)(EditControl ? SurfaceBrush() : BackgroundBrush());
}

// Best-effort dark visual style for native/common controls. uxtheme.dll is
// loaded dynamically, so no new link dependency is added to the build.
// Common controls only honour the DarkMode_* visual styles when the process
// opts into dark mode. Export 135 is SetPreferredAppMode (AllowAppUseDarkMode).
// Loaded dynamically to avoid a new link dependency.
inline void EnableProcessDarkMode(void)
{
    static bool Attempted = false;
    if (Attempted)
    {
        return;
    }
    Attempted = true;

    typedef int(WINAPI * SET_PREFERRED_APP_MODE)(int);
    HMODULE UxTheme = ::LoadLibraryW(L"uxtheme.dll");
    if (UxTheme == nullptr)
    {
        return;
    }
    SET_PREFERRED_APP_MODE SetPreferredAppMode = (SET_PREFERRED_APP_MODE)::GetProcAddress(UxTheme, (LPCSTR)135);
    if (SetPreferredAppMode != nullptr)
    {
        SetPreferredAppMode(1); // AllowAppUseDarkMode
    }
    ::FreeLibrary(UxTheme);
}

inline bool SetDarkControl(HWND hWnd)
{
    typedef HRESULT(WINAPI * SET_WINDOW_THEME)(HWND, LPCWSTR, LPCWSTR);
    HMODULE UxTheme = ::LoadLibraryW(L"uxtheme.dll");
    if (UxTheme == nullptr || hWnd == nullptr)
    {
        if (UxTheme != nullptr)
        {
            ::FreeLibrary(UxTheme);
        }
        return false;
    }
    SET_WINDOW_THEME SetWindowTheme = (SET_WINDOW_THEME)::GetProcAddress(UxTheme, "SetWindowTheme");
    bool Applied = false;
    if (SetWindowTheme != nullptr)
    {
        Applied = SUCCEEDED(SetWindowTheme(hWnd, L"DarkMode_Explorer", nullptr));
        if (!Applied)
        {
            Applied = SUCCEEDED(SetWindowTheme(hWnd, L"Explorer", nullptr));
        }
    }
    ::FreeLibrary(UxTheme);
    return Applied;
}

inline void DisableControlTheme(HWND hWnd)
{
    typedef HRESULT(WINAPI * SET_WINDOW_THEME)(HWND, LPCWSTR, LPCWSTR);
    HMODULE UxTheme = ::LoadLibraryW(L"uxtheme.dll");
    if (UxTheme == nullptr)
    {
        return;
    }
    SET_WINDOW_THEME SetWindowTheme = (SET_WINDOW_THEME)::GetProcAddress(UxTheme, "SetWindowTheme");
    if (SetWindowTheme != nullptr)
    {
        SetWindowTheme(hWnd, L"", nullptr);
    }
    ::FreeLibrary(UxTheme);
}

inline LRESULT CALLBACK ButtonProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR /*uIDSubclass*/, DWORD_PTR /*dwRefData*/)
{
    if (uMsg == WM_PAINT)
    {
        PAINTSTRUCT Paint;
        HDC hdc = ::BeginPaint(hWnd, &Paint);
        RECT Rect;
        ::GetClientRect(hWnd, &Rect);

        const LONG Style = ::GetWindowLongPtr(hWnd, GWL_STYLE);
        const bool Checked = ::SendMessage(hWnd, BM_GETCHECK, 0, 0) == BST_CHECKED;
        const bool Focused = ::GetFocus() == hWnd;

        HBRUSH Fill = ::CreateSolidBrush(Checked ? Selection : Surface);
        ::FillRect(hdc, &Rect, Fill);
        ::DeleteObject(Fill);

        HBRUSH Edge = ::CreateSolidBrush((Checked || Focused) ? Accent : Border);
        ::FrameRect(hdc, &Rect, Edge);
        ::DeleteObject(Edge);

        wchar_t Label[512] = {0};
        ::GetWindowTextW(hWnd, Label, _countof(Label));

        HFONT Font = (HFONT)::SendMessage(hWnd, WM_GETFONT, 0, 0);
        HGDIOBJ OldFont = ::SelectObject(hdc, Font != nullptr ? Font : ::GetStockObject(DEFAULT_GUI_FONT));
        ::SetBkMode(hdc, TRANSPARENT);
        ::SetTextColor(hdc, ::IsWindowEnabled(hWnd) ? (Checked ? Accent : Text) : Muted);

        UINT Flags = DT_CENTER | DT_VCENTER;
        Flags |= (Style & BS_MULTILINE) != 0 ? DT_WORDBREAK : DT_SINGLELINE;
        ::DrawTextW(hdc, Label, -1, &Rect, Flags);
        ::SelectObject(hdc, OldFont);
        ::EndPaint(hWnd, &Paint);
        return 0;
    }
    if (uMsg == WM_ERASEBKGND)
    {
        return 1;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

inline LRESULT CALLBACK ComboBoxProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR /*uIDSubclass*/, DWORD_PTR /*dwRefData*/)
{
    if (uMsg == WM_PAINT)
    {
        PAINTSTRUCT Paint;
        HDC hdc = ::BeginPaint(hWnd, &Paint);
        RECT Rect;
        ::GetClientRect(hWnd, &Rect);

        HBRUSH Fill = ::CreateSolidBrush(Surface);
        ::FillRect(hdc, &Rect, Fill);
        ::DeleteObject(Fill);

        HBRUSH Edge = ::CreateSolidBrush(Border);
        ::FrameRect(hdc, &Rect, Edge);
        ::DeleteObject(Edge);

        int Selection = (int)::SendMessage(hWnd, CB_GETCURSEL, 0, 0);
        wchar_t Label[512] = {0};
        if (Selection != CB_ERR)
        {
            ::SendMessage(hWnd, CB_GETLBTEXT, (WPARAM)Selection, (LPARAM)Label);
        }

        HFONT Font = (HFONT)::SendMessage(hWnd, WM_GETFONT, 0, 0);
        HGDIOBJ OldFont = ::SelectObject(hdc, Font != nullptr ? Font : ::GetStockObject(DEFAULT_GUI_FONT));
        ::SetBkMode(hdc, TRANSPARENT);
        ::SetTextColor(hdc, ::IsWindowEnabled(hWnd) ? Text : Muted);

        RECT TextRect = Rect;
        TextRect.left += 4;
        TextRect.right -= 20;
        ::DrawTextW(hdc, Label, -1, &TextRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        RECT ArrowRect = {Rect.right - 20, Rect.top, Rect.right - 2, Rect.bottom};
        ::SetTextColor(hdc, Text);
        ::DrawTextW(hdc, L"\x25BE", -1, &ArrowRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        ::SelectObject(hdc, OldFont);
        ::EndPaint(hWnd, &Paint);
        return 0;
    }
    if (uMsg == WM_ERASEBKGND)
    {
        return 1;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

inline BOOL CALLBACK ThemeChildProc(HWND hWnd, LPARAM /*Param*/)
{
    wchar_t ClassName[64];
    const int Length = ::GetClassNameW(hWnd, ClassName, _countof(ClassName));
    // A themed edit control ignores WM_CTLCOLOREDIT and repaints itself white;
    // remove its visual style so the parent brush can darken it instead.
    if (Length > 0 && _wcsicmp(ClassName, L"Edit") == 0)
    {
        DisableControlTheme(hWnd);
        // The native client-edge draws a light 1px border around the brush.
        ::SetWindowLongPtr(hWnd, GWL_EXSTYLE, ::GetWindowLongPtr(hWnd, GWL_EXSTYLE) & ~WS_EX_CLIENTEDGE);
        ::SetWindowPos(hWnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    }
    else if (Length > 0 && _wcsicmp(ClassName, L"ComboBox") == 0)
    {
        // A CBS_DROPDOWNLIST paints its static button area with system colors
        // and ignores WM_CTLCOLOR*. Take over its painting entirely.
        ::SetWindowSubclass(hWnd, ComboBoxProc, 2, 0);
    }
    else if (Length > 0 && _wcsicmp(ClassName, L"Button") == 0)
    {
        // Push buttons and BS_PUSHLIKE radio buttons keep a light system face
        // even with DarkMode_Explorer; draw them in the theme palette instead.
        ::SetWindowSubclass(hWnd, ButtonProc, 3, 0);
    }
    else
    {
        SetDarkControl(hWnd);
    }
    return TRUE;
}

inline void ThemeControls(HWND hWnd)
{
    SetDarkControl(hWnd);
    ::EnumChildWindows(hWnd, ThemeChildProc, 0);
}

// Static labels, edit boxes and list boxes are painted by the parent through
// WM_CTLCOLOR*. A single subclass keeps every settings page in the palette
// without touching the individual WTL message maps.
inline LRESULT CALLBACK DialogCtlColorProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR /*uIDSubclass*/, DWORD_PTR /*dwRefData*/)
{
    switch (uMsg)
    {
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
        return CtlColor((HDC)wParam);
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
        return CtlColor((HDC)wParam, true);
    default:
        return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
    }
}

inline bool ThemeDialog(HWND hWnd)
{
    if (hWnd == nullptr)
    {
        return false;
    }
    EnableProcessDarkMode();
    ThemeControls(hWnd);
    return ::SetWindowSubclass(hWnd, DialogCtlColorProc, 1, 0) != FALSE;
}

inline bool ThemePopupMenu(HMENU hMenu)
{
    if (hMenu == nullptr)
    {
        return false;
    }
    MENUINFO Info;
    memset(&Info, 0, sizeof(Info));
    Info.cbSize = sizeof(Info);
    Info.fMask = MIM_BACKGROUND | MIM_APPLYTOSUBMENUS;
    Info.hbrBack = MenuSurfaceBrush();
    return ::SetMenuInfo(hMenu, &Info) != FALSE;
}

// Best-effort dark caption for dialogs; older Windows keeps the system frame.
inline void SetDarkCaption(HWND hWnd)
{
    typedef HRESULT(WINAPI * DWM_SET_WINDOW_ATTRIBUTE)(HWND, DWORD, const void *, DWORD);
    HMODULE DwmApi = ::LoadLibraryW(L"dwmapi.dll");
    if (DwmApi == nullptr)
    {
        return;
    }
    DWM_SET_WINDOW_ATTRIBUTE SetAttribute = (DWM_SET_WINDOW_ATTRIBUTE)::GetProcAddress(DwmApi, "DwmSetWindowAttribute");
    if (SetAttribute != nullptr)
    {
        BOOL DarkMode = TRUE;
        COLORREF CaptionColor = Surface;
        COLORREF TextColor = Text;
        SetAttribute(hWnd, 20, &DarkMode, sizeof(DarkMode));
        SetAttribute(hWnd, 35, &CaptionColor, sizeof(CaptionColor));
        SetAttribute(hWnd, 36, &TextColor, sizeof(TextColor));
    }
    ::FreeLibrary(DwmApi);
}
} // namespace Shell64Theme
