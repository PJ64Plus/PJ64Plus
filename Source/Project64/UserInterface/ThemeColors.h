#pragma once

#include <windows.h>

// Shared Win32-GDI palette for Shell64 dialogs. No GDI+ or Direct2D needed.
namespace Shell64Theme
{
const COLORREF Background = RGB(0x0B, 0x0F, 0x13);
const COLORREF Surface = RGB(0x15, 0x1D, 0x23);
const COLORREF Border = RGB(0x2D, 0x34, 0x38);
const COLORREF Accent = RGB(0x35, 0xBD, 0xA9);
const COLORREF AccentTint = RGB(0x12, 0x31, 0x2D);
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
        ::SetBkMode(hdc, TRANSPARENT);
        ::SetBkColor(hdc, EditControl ? Surface : Background);
    }
    return (LRESULT)(EditControl ? SurfaceBrush() : BackgroundBrush());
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
