#pragma once

#include <windows.h>

// Shared Win32-GDI palette for Shell64 dialogs. No GDI+ or Direct2D needed.
namespace Shell64Theme
{
const COLORREF Background = RGB(0x11, 0x12, 0x14);
const COLORREF Surface = RGB(0x17, 0x19, 0x1D);
const COLORREF Border = RGB(0x26, 0x2A, 0x32);
const COLORREF Accent = RGB(0xD9, 0x77, 0x06);
const COLORREF AccentTint = RGB(0x23, 0x1B, 0x11);
const COLORREF Text = RGB(0xEC, 0xEE, 0xF2);
const COLORREF Muted = RGB(0x9B, 0xA3, 0xB0);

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
