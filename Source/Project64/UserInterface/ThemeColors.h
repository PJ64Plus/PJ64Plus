#pragma once

#include <commctrl.h>
#include <vector>
#include <windows.h>

// Shared Win32-GDI palette for PJ64Plus dialogs. No GDI+ or Direct2D needed.
namespace PJ64PlusTheme
{
const COLORREF Background = RGB(0x0B, 0x0F, 0x13);
const COLORREF Surface = RGB(0x15, 0x1D, 0x23);
const COLORREF MenuSurface = RGB(0x10, 0x16, 0x1B);
const COLORREF Border = RGB(0x2D, 0x34, 0x38);
const COLORREF Accent = RGB(0x35, 0xBD, 0xA9);
const COLORREF Selection = RGB(0x20, 0x2B, 0x34);
const COLORREF Text = RGB(0xDC, 0xE4, 0xE6);
const COLORREF Muted = RGB(0x8C, 0x99, 0x9E);
const COLORREF Tick = RGB(0x4A, 0x56, 0x5C);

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

inline HBRUSH TickBrush(void)
{
    static HBRUSH Brush = ::CreateSolidBrush(Tick);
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
// opts into dark mode. Export 135 is SetPreferredAppMode; ForceDark (2) keeps
// PJ64Plus dark even when the user's Windows app mode is light.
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
        SetPreferredAppMode(2); // ForceDark
    }
    ::FreeLibrary(UxTheme);
}

inline void AllowDarkModeForControl(HWND hWnd)
{
    typedef bool(WINAPI * ALLOW_DARK_MODE_FOR_WINDOW)(HWND, bool);
    static ALLOW_DARK_MODE_FOR_WINDOW AllowDarkModeForWindow = nullptr;
    static bool Resolved = false;
    if (!Resolved)
    {
        Resolved = true;
        HMODULE UxTheme = ::LoadLibraryW(L"uxtheme.dll");
        if (UxTheme != nullptr)
        {
            AllowDarkModeForWindow = (ALLOW_DARK_MODE_FOR_WINDOW)::GetProcAddress(UxTheme, (LPCSTR)133);
            ::FreeLibrary(UxTheme);
        }
    }
    if (AllowDarkModeForWindow != nullptr && hWnd != nullptr)
    {
        AllowDarkModeForWindow(hWnd, true);
    }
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
        AllowDarkModeForControl(hWnd);
        Applied = SUCCEEDED(SetWindowTheme(hWnd, L"Explorer", nullptr));
        if (!Applied)
        {
            Applied = SUCCEEDED(SetWindowTheme(hWnd, L"DarkMode_Explorer", nullptr));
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

// Scrollbars on classic common controls are painted by comctl32 itself, not by
// the owning window's WM_NCPAINT, so they keep the light system colour even
// when the control face is custom drawn. The dark Explorer theme is the only
// supported way to get dark scrollbars; it does not affect the item colours
// that the caller sets through the control's own messages.
inline bool ApplyDarkExplorerTheme(HWND hWnd)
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
        AllowDarkModeForControl(hWnd);
        Applied = SUCCEEDED(SetWindowTheme(hWnd, L"DarkMode_Explorer", nullptr));
    }
    ::FreeLibrary(UxTheme);
    return Applied;
}

inline void PaintButton(HWND hWnd, HDC hdc)
{
    RECT Rect;
    ::GetClientRect(hWnd, &Rect);

    const LONG Style = (LONG)::GetWindowLongPtr(hWnd, GWL_STYLE);
    const UINT ButtonType = (UINT)Style & BS_TYPEMASK;
    const bool Checked = ::SendMessage(hWnd, BM_GETCHECK, 0, 0) == BST_CHECKED;
    const bool Focused = ::GetFocus() == hWnd;

    wchar_t Label[512] = {0};
    ::GetWindowTextW(hWnd, Label, _countof(Label));

    HFONT Font = (HFONT)::SendMessage(hWnd, WM_GETFONT, 0, 0);
    HGDIOBJ OldFont = ::SelectObject(hdc, Font != nullptr ? Font : ::GetStockObject(DEFAULT_GUI_FONT));

    // Group boxes frame a group instead of acting like a button, so keep
    // their native layout: a transparent interior, border and top-left
    // label. Filling the whole rectangle would paint over sibling controls
    // such as trackbars that sit inside the group.
    if (ButtonType == BS_GROUPBOX)
    {
        // The native group box repaints a 2px-inset frame whenever its label
        // text changes (the deadzone slider updates it on every drag step).
        // That frame uses the system face colour, so clear the whole client
        // first; WS_CLIPSIBLINGS (set in ThemeChildProc) keeps this from
        // painting over the slider that sits inside the group.
        ::FillRect(hdc, &Rect, BackgroundBrush());
        ::FrameRect(hdc, &Rect, BorderBrush());
        if (Label[0] != 0)
        {
            RECT LabelRect = Rect;
            LabelRect.left += 8;
            LabelRect.right -= 8;
            SIZE LabelSize = {0};
            ::GetTextExtentPoint32W(hdc, Label, (int)wcslen(Label), &LabelSize);
            RECT Gap = {LabelRect.left - 3, Rect.top - 1, LabelRect.left + LabelSize.cx + 3, Rect.top + 2};
            ::FillRect(hdc, &Gap, BackgroundBrush());
            ::SetBkMode(hdc, TRANSPARENT);
            ::SetTextColor(hdc, Muted);
            ::DrawTextW(hdc, Label, -1, &LabelRect, DT_LEFT | DT_TOP | DT_SINGLELINE);
        }
        ::SelectObject(hdc, OldFont);
        return;
    }

    // Check boxes and radio buttons are not push buttons. Painting them like
    // one would fill the whole rectangle and remove the glyph, so draw the
    // PJ64Plus glyph and label ourselves. BS_PUSHLIKE controls stay buttons.
    const bool IsRadio = ButtonType == BS_RADIOBUTTON || ButtonType == BS_AUTORADIOBUTTON;
    const bool IsCheck = ButtonType == BS_CHECKBOX || ButtonType == BS_AUTOCHECKBOX ||
                         ButtonType == BS_3STATE || ButtonType == BS_AUTO3STATE;
    if ((IsRadio || IsCheck) && (Style & BS_PUSHLIKE) == 0)
    {
        ::FillRect(hdc, &Rect, BackgroundBrush());

        const int Height = Rect.bottom - Rect.top;
        int GlyphSize = Height - 2;
        if (GlyphSize > 13)
        {
            GlyphSize = 13;
        }
        if (GlyphSize < 7)
        {
            GlyphSize = 7;
        }
        RECT Glyph = {Rect.left + 1, Rect.top + (Height - GlyphSize) / 2,
                      Rect.left + 1 + GlyphSize, Rect.top + (Height - GlyphSize) / 2 + GlyphSize};
        if (Glyph.right > Rect.right)
        {
            Glyph.right = Rect.right;
        }

        HPEN BorderPen = ::CreatePen(PS_SOLID, 1, Border);
        HGDIOBJ OldPen = ::SelectObject(hdc, BorderPen);
        HGDIOBJ OldBrush = ::SelectObject(hdc, SurfaceBrush());

        if (IsRadio)
        {
            ::Ellipse(hdc, Glyph.left, Glyph.top, Glyph.right, Glyph.bottom);
            if (Checked)
            {
                RECT Dot = Glyph;
                ::InflateRect(&Dot, -3, -3);
                ::SelectObject(hdc, ::GetStockObject(NULL_PEN));
                ::SelectObject(hdc, AccentBrush());
                ::Ellipse(hdc, Dot.left, Dot.top, Dot.right, Dot.bottom);
            }
        }
        else
        {
            ::Rectangle(hdc, Glyph.left, Glyph.top, Glyph.right, Glyph.bottom);
            if (Checked)
            {
                HPEN CheckPen = ::CreatePen(PS_SOLID, 2, Accent);
                HGDIOBJ OldCheckPen = ::SelectObject(hdc, CheckPen);
                ::SelectObject(hdc, ::GetStockObject(NULL_BRUSH));
                ::MoveToEx(hdc, Glyph.left + 3, Glyph.top + GlyphSize / 2, nullptr);
                ::LineTo(hdc, Glyph.left + GlyphSize * 2 / 5, Glyph.top + GlyphSize - 4);
                ::LineTo(hdc, Glyph.right - 3, Glyph.top + 3);
                ::SelectObject(hdc, OldCheckPen);
                ::DeleteObject(CheckPen);
            }
        }

        ::SelectObject(hdc, OldPen);
        ::SelectObject(hdc, OldBrush);
        ::DeleteObject(BorderPen);

        RECT TextRect = Rect;
        TextRect.left = Glyph.right + 5;
        TextRect.right -= 2;
        ::SetBkMode(hdc, TRANSPARENT);
        ::SetTextColor(hdc, ::IsWindowEnabled(hWnd) ? Text : Muted);
        ::DrawTextW(hdc, Label, -1, &TextRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (Focused)
        {
            // DrawFocusRect XORs against the dark face and therefore shows up
            // as a bright white dotted box. Use a themed dotted accent frame
            // instead so keyboard focus stays visible without breaking the
            // dark palette (the controller tabs auto-focus their check box).
            RECT FocusRect = TextRect;
            HPEN FocusPen = ::CreatePen(PS_DOT, 1, Accent);
            HGDIOBJ OldFocusPen = ::SelectObject(hdc, FocusPen);
            HGDIOBJ OldFocusBrush = ::SelectObject(hdc, ::GetStockObject(NULL_BRUSH));
            ::Rectangle(hdc, FocusRect.left, FocusRect.top, FocusRect.right, FocusRect.bottom);
            ::SelectObject(hdc, OldFocusBrush);
            ::SelectObject(hdc, OldFocusPen);
            ::DeleteObject(FocusPen);
        }

        ::SelectObject(hdc, OldFont);
        return;
    }

    HBRUSH Fill = ::CreateSolidBrush(Checked ? Selection : Surface);
    ::FillRect(hdc, &Rect, Fill);
    ::DeleteObject(Fill);

    const bool IsIconButton = (Style & BS_ICON) != 0;
    HBRUSH Edge = ::CreateSolidBrush((Checked || (Focused && !IsIconButton)) ? Accent : Border);
    ::FrameRect(hdc, &Rect, Edge);
    ::DeleteObject(Edge);

    // Icon buttons have an empty caption and an HICON instead (the cheat
    // panel uses a full-height 16px strip). Drawing the caption gives a
    // stretched "Button1" over the strip, so paint the icon itself at its
    // native size and centre it in the client area.
    if ((Style & BS_ICON) != 0)
    {
        HICON Icon = (HICON)::SendMessageW(hWnd, BM_GETIMAGE, IMAGE_ICON, 0);
        if (Icon != nullptr)
        {
            int IconWidth = 16;
            int IconHeight = 16;
            ICONINFO Info = {0};
            if (::GetIconInfo(Icon, &Info))
            {
                BITMAP ColorBitmap = {0};
                if (::GetObject(Info.hbmColor, sizeof(ColorBitmap), &ColorBitmap) != 0)
                {
                    IconWidth = ColorBitmap.bmWidth;
                    IconHeight = ColorBitmap.bmHeight;
                }
                if (Info.hbmColor != nullptr)
                {
                    ::DeleteObject(Info.hbmColor);
                }
                if (Info.hbmMask != nullptr)
                {
                    ::DeleteObject(Info.hbmMask);
                }
            }
            const int IconX = Rect.left + (Rect.right - Rect.left - IconWidth) / 2;
            const int IconY = Rect.top + (Rect.bottom - Rect.top - IconHeight) / 2;
            if (Focused)
            {
                // A full-height accent frame around a 16px strip looks like a
                // giant teal box, so highlight only the area around the icon.
                RECT Band = {Rect.left + 1, IconY - 3, Rect.right - 1, IconY + IconHeight + 3};
                HBRUSH BandBrush = ::CreateSolidBrush(Selection);
                ::FillRect(hdc, &Band, BandBrush);
                ::DeleteObject(BandBrush);
            }
            ::DrawIconEx(hdc, IconX, IconY, Icon, IconWidth, IconHeight, 0, nullptr, DI_NORMAL);
            ::SelectObject(hdc, OldFont);
            return;
        }
    }

    ::SetBkMode(hdc, TRANSPARENT);
    ::SetTextColor(hdc, ::IsWindowEnabled(hWnd) ? (Checked ? Accent : Text) : Muted);

    UINT Flags = DT_CENTER | DT_VCENTER;
    Flags |= (Style & BS_MULTILINE) != 0 ? DT_WORDBREAK : DT_SINGLELINE;
    ::DrawTextW(hdc, Label, -1, &Rect, Flags);
    ::SelectObject(hdc, OldFont);
}

inline LRESULT CALLBACK ButtonProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR /*uIDSubclass*/, DWORD_PTR /*dwRefData*/)
{
    if (uMsg == WM_PAINT)
    {
        PAINTSTRUCT Paint;
        HDC hdc = ::BeginPaint(hWnd, &Paint);
        PaintButton(hWnd, hdc);
        ::EndPaint(hWnd, &Paint);
        return 0;
    }
    // The dialog manager and themed parents sometimes ask the control to
    // render into a memory DC. Without this handler the native white button
    // leaks back into the dialog after state changes.
    if (uMsg == WM_PRINTCLIENT || uMsg == WM_PRINT)
    {
        PaintButton(hWnd, (HDC)wParam);
        return 0;
    }
    if (uMsg == WM_ERASEBKGND)
    {
        return 1;
    }
    // Enabling the Apply/OK buttons after a settings change triggers a
    // native repaint of the button face. Forward the message first (so the
    // control updates its state), then repaint the whole button with our
    // palette so it cannot stay stuck on the system white face.
    switch (uMsg)
    {
    case WM_ENABLE:
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_THEMECHANGED:
    case WM_SYSCOLORCHANGE:
    case WM_SETTEXT:
    case BM_SETSTATE:
    case BM_SETCHECK:
    {
        LRESULT Result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
        ::RedrawWindow(hWnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
        return Result;
    }
    default:
        break;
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

        int Selected = (int)::SendMessage(hWnd, CB_GETCURSEL, 0, 0);
        wchar_t Label[512] = {0};
        if (Selected != CB_ERR)
        {
            ::SendMessage(hWnd, CB_GETLBTEXT, (WPARAM)Selected, (LPARAM)Label);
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

inline LRESULT CALLBACK TabProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR /*uIDSubclass*/, DWORD_PTR /*dwRefData*/)
{
    if (uMsg == WM_ERASEBKGND)
    {
        HDC hdc = (HDC)wParam;
        RECT Rect;
        ::GetClientRect(hWnd, &Rect);
        ::FillRect(hdc, &Rect, BackgroundBrush());
        return 1;
    }
    if (uMsg == WM_PAINT)
    {
        const LONG Style = (LONG)::GetWindowLongPtr(hWnd, GWL_STYLE);
        if ((Style & TCS_OWNERDRAWFIXED) != 0)
        {
            return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
        }

        PAINTSTRUCT Paint;
        HDC hdc = ::BeginPaint(hWnd, &Paint);
        RECT Client;
        ::GetClientRect(hWnd, &Client);
        ::FillRect(hdc, &Client, BackgroundBrush());

        HFONT Font = (HFONT)::SendMessage(hWnd, WM_GETFONT, 0, 0);
        HGDIOBJ OldFont = ::SelectObject(hdc, Font != nullptr ? Font : ::GetStockObject(DEFAULT_GUI_FONT));

        const int Count = (int)::SendMessage(hWnd, TCM_GETITEMCOUNT, 0, 0);
        const int Current = (int)::SendMessage(hWnd, TCM_GETCURSEL, 0, 0);
        LONG Bottom = 0;

        for (int Index = 0; Index < Count; ++Index)
        {
            RECT ItemRect;
            if (!::SendMessage(hWnd, TCM_GETITEMRECT, (WPARAM)Index, (LPARAM)&ItemRect))
            {
                continue;
            }
            if (ItemRect.bottom > Bottom)
            {
                Bottom = ItemRect.bottom;
            }

            TCITEMW Item;
            memset(&Item, 0, sizeof(Item));
            wchar_t Label[256] = {0};
            Item.mask = TCIF_TEXT;
            Item.pszText = Label;
            Item.cchTextMax = _countof(Label);
            ::SendMessageW(hWnd, TCM_GETITEMW, (WPARAM)Index, (LPARAM)&Item);

            const bool Selected = Index == Current;
            HBRUSH Fill = ::CreateSolidBrush(Selected ? Surface : Background);
            ::FillRect(hdc, &ItemRect, Fill);
            ::DeleteObject(Fill);

            HBRUSH Edge = ::CreateSolidBrush(Selected ? Accent : Border);
            ::FrameRect(hdc, &ItemRect, Edge);
            ::DeleteObject(Edge);

            if (Selected)
            {
                // Merge the selected tab with the page area below it.
                RECT Merge = ItemRect;
                Merge.top = ItemRect.bottom - 1;
                ::FillRect(hdc, &Merge, SurfaceBrush());
            }

            ::SetBkMode(hdc, TRANSPARENT);
            ::SetTextColor(hdc, Selected ? Text : Muted);
            RECT TextRect = ItemRect;
            TextRect.left += 6;
            TextRect.right -= 6;
            ::DrawTextW(hdc, Label, -1, &TextRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }

        ::SelectObject(hdc, OldFont);

        if (Bottom > 0 && Bottom < Client.bottom)
        {
            RECT Page = {0, Bottom, Client.right, Client.bottom};
            ::FrameRect(hdc, &Page, BorderBrush());
        }

        ::EndPaint(hWnd, &Paint);
        return 0;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// Map a client point to a trackbar value using the same geometry as the
// custom painter below.
inline int TrackBarValueFromPoint(HWND hWnd, POINT Point)
{
    RECT Client;
    ::GetClientRect(hWnd, &Client);
    const LONG Style = (LONG)::GetWindowLongPtr(hWnd, GWL_STYLE);
    const bool Vertical = (Style & TBS_VERT) != 0;
    const int Margin = 8;
    const int MinValue = (int)::SendMessageW(hWnd, TBM_GETRANGEMIN, 0, 0);
    const int MaxValue = (int)::SendMessageW(hWnd, TBM_GETRANGEMAX, 0, 0);
    if (MaxValue <= MinValue)
    {
        return MinValue;
    }

    int Span;
    int Offset;
    if (Vertical)
    {
        const int Top = Client.top + Margin;
        Span = (Client.bottom - Margin) - Top;
        Offset = Point.y - Top;
    }
    else
    {
        const int Left = Client.left + Margin;
        Span = (Client.right - Margin) - Left;
        Offset = Point.x - Left;
    }
    if (Span <= 0)
    {
        return MinValue;
    }
    if (Offset < 0)
    {
        Offset = 0;
    }
    if (Offset > Span)
    {
        Offset = Span;
    }
    return MinValue + (int)(((LONGLONG)Offset * (MaxValue - MinValue) + Span / 2) / Span);
}

inline void NotifyTrackBar(HWND hWnd, int Code, bool Vertical)
{
    HWND Parent = ::GetParent(hWnd);
    if (Parent == nullptr)
    {
        return;
    }
    const int Position = (int)::SendMessageW(hWnd, TBM_GETPOS, 0, 0);
    ::SendMessageW(Parent, Vertical ? WM_VSCROLL : WM_HSCROLL,
                   MAKEWPARAM((WORD)Code, (WORD)Position), (LPARAM)hWnd);
}

// The native trackbar runs its own modal tracking loop while the thumb is
// dragged. That loop paints the control directly with the classic 3D edge
// colours and ignores our WM_PAINT, which is where the white border comes
// from. Update the position ourselves instead, exactly like the painter maps
// it, and never hand the drag to the common control.
inline void UpdateTrackBarFromMouse(HWND hWnd, LPARAM lParam)
{
    POINT Point;
    Point.x = (LONG)(short)LOWORD(lParam);
    Point.y = (LONG)(short)HIWORD(lParam);
    const bool Vertical = ((LONG)::GetWindowLongPtr(hWnd, GWL_STYLE) & TBS_VERT) != 0;
    const int Value = TrackBarValueFromPoint(hWnd, Point);
    const int Current = (int)::SendMessageW(hWnd, TBM_GETPOS, 0, 0);
    if (Value != Current)
    {
        // Redraw ourselves; asking the control to redraw would repaint it with
        // the classic theme for a frame.
        ::SendMessageW(hWnd, TBM_SETPOS, FALSE, Value);
    }
    NotifyTrackBar(hWnd, TB_THUMBTRACK, Vertical);
    ::InvalidateRect(hWnd, nullptr, FALSE);
    ::UpdateWindow(hWnd);
}

inline LRESULT CALLBACK TrackBarProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR /*uIDSubclass*/, DWORD_PTR /*dwRefData*/)
{
    if (uMsg == WM_ERASEBKGND)
    {
        HDC hdc = (HDC)wParam;
        RECT Rect;
        ::GetClientRect(hWnd, &Rect);
        ::FillRect(hdc, &Rect, BackgroundBrush());
        return 1;
    }
    // Thumb dragging is handled entirely here: the native tracking loop would
    // paint the groove and thumb with the light classic edge colours.
    if (uMsg == WM_LBUTTONDOWN || uMsg == WM_LBUTTONDBLCLK)
    {
        if (!::IsWindowEnabled(hWnd))
        {
            return 0;
        }
        ::SetFocus(hWnd);
        ::SetCapture(hWnd);
        UpdateTrackBarFromMouse(hWnd, lParam);
        return 0;
    }
    if (uMsg == WM_MOUSEMOVE)
    {
        if (::GetCapture() == hWnd)
        {
            UpdateTrackBarFromMouse(hWnd, lParam);
            return 0;
        }
        return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
    }
    if (uMsg == WM_LBUTTONUP)
    {
        if (::GetCapture() == hWnd)
        {
            const bool Vertical = ((LONG)::GetWindowLongPtr(hWnd, GWL_STYLE) & TBS_VERT) != 0;
            UpdateTrackBarFromMouse(hWnd, lParam);
            ::ReleaseCapture();
            NotifyTrackBar(hWnd, TB_THUMBPOSITION, Vertical);
            NotifyTrackBar(hWnd, TB_ENDTRACK, Vertical);
            ::InvalidateRect(hWnd, nullptr, FALSE);
        }
        return 0;
    }
    if (uMsg == WM_CAPTURECHANGED)
    {
        ::InvalidateRect(hWnd, nullptr, FALSE);
        return 0;
    }
    if (uMsg == WM_KEYDOWN || uMsg == WM_KEYUP || uMsg == WM_MOUSEWHEEL || uMsg == WM_TIMER)
    {
        LRESULT Result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
        ::RedrawWindow(hWnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
        return Result;
    }
    if (uMsg == WM_PAINT)
    {
        PAINTSTRUCT Paint;
        HDC hdc = ::BeginPaint(hWnd, &Paint);

        RECT Client;
        ::GetClientRect(hWnd, &Client);
        ::FillRect(hdc, &Client, BackgroundBrush());

        const LONG Style = (LONG)::GetWindowLongPtr(hWnd, GWL_STYLE);
        const bool Vertical = (Style & TBS_VERT) != 0;
        const bool Enabled = ::IsWindowEnabled(hWnd) != FALSE;
        const bool TicksBoth = (Style & TBS_BOTH) != 0;
        const bool TicksAbove = (Style & TBS_TOP) != 0;
        const bool TicksBelow = (Style & TBS_BOTTOM) != 0;

        // Custom geometry: the control's own TBM_GETCHANNELRECT and
        // TBM_GETTHUMBRECT replies are unusable in this build (they return
        // zero and leave stale rectangles behind), so lay the groove out from
        // the client area and map values to pixels ourselves.
        const int Margin = 8;
        const int Thickness = 4;
        const int ThumbLength = 18;
        const int ThumbBreadth = 9;

        RECT Channel = Client;
        if (Vertical)
        {
            Channel.top = Client.top + Margin;
            Channel.bottom = Client.bottom - Margin;
        }
        else
        {
            Channel.left = Client.left + Margin;
            Channel.right = Client.right - Margin;
        }

        // Channel groove, centred in the control.
        RECT Groove;
        if (Vertical)
        {
            const int CenterX = (Channel.left + Channel.right) / 2;
            Groove.left = CenterX - Thickness / 2;
            Groove.right = Groove.left + Thickness;
            Groove.top = Channel.top;
            Groove.bottom = Channel.bottom;
        }
        else
        {
            const int CenterY = (Channel.top + Channel.bottom) / 2;
            Groove.top = CenterY - Thickness / 2;
            Groove.bottom = Groove.top + Thickness;
            Groove.left = Channel.left;
            Groove.right = Channel.right;
        }

        const int MinValue = (int)::SendMessage(hWnd, TBM_GETRANGEMIN, 0, 0);
        const int MaxValue = (int)::SendMessage(hWnd, TBM_GETRANGEMAX, 0, 0);
        int TicCount = (int)::SendMessage(hWnd, TBM_GETNUMTICS, 0, 0);
        if (TicCount < 2 && (Style & TBS_AUTOTICKS) != 0)
        {
            // Fall back to a readable ladder if the control does not expose
            // its automatic ticks.
            TicCount = 6;
        }

        // Ticks: the control reports how many there are, but its pixel
        // positions (TBM_GETTICPOS) are unusable here, so spread the ticks
        // evenly across the channel ourselves.
        const int TicLength = 4;
        const int TicGap = 2;
        for (int Index = 0; Index < TicCount; ++Index)
        {
            const int Fraction = (TicCount > 1) ? (Index * 1000) / (TicCount - 1) : 0;
            if (Vertical)
            {
                // Vertical trackbars run from the minimum at the top to the
                // maximum at the bottom (the audio page inverts its value).
                const int Span = Channel.bottom - Channel.top - 1;
                const int TicY = Channel.top + (Fraction * Span + 500) / 1000;
                if (TicksBoth || (!TicksAbove && !TicksBelow))
                {
                    RECT LeftTic = {Groove.left - TicGap - TicLength, TicY, Groove.left - TicGap, TicY + 1};
                    RECT RightTic = {Groove.right + TicGap, TicY, Groove.right + TicGap + TicLength, TicY + 1};
                    ::FillRect(hdc, &LeftTic, TickBrush());
                    ::FillRect(hdc, &RightTic, TickBrush());
                }
                else
                {
                    RECT Tic = {Groove.right + TicGap, TicY, Groove.right + TicGap + TicLength, TicY + 1};
                    ::FillRect(hdc, &Tic, TickBrush());
                }
            }
            else
            {
                const int Span = Channel.right - Channel.left - 1;
                const int TicX = Channel.left + (Fraction * Span + 500) / 1000;
                const bool DrawAbove = TicksBoth || TicksAbove;
                const bool DrawBelow = TicksBoth || (!TicksAbove && !TicksBelow);
                if (DrawAbove)
                {
                    RECT Tic = {TicX, Groove.top - TicGap - TicLength, TicX + 1, Groove.top - TicGap};
                    ::FillRect(hdc, &Tic, TickBrush());
                }
                if (DrawBelow)
                {
                    RECT Tic = {TicX, Groove.bottom + TicGap, TicX + 1, Groove.bottom + TicGap + TicLength};
                    ::FillRect(hdc, &Tic, TickBrush());
                }
            }
        }

        ::FillRect(hdc, &Groove, SurfaceBrush());
        ::FrameRect(hdc, &Groove, BorderBrush());

        // Thumb: a small accent pill placed from the current value.
        const int Value = (int)::SendMessage(hWnd, TBM_GETPOS, 0, 0);
        const int ValueSpan = MaxValue > MinValue ? MaxValue - MinValue : 1;
        const int ValueOffset = (int)(((LONGLONG)(Value - MinValue) * 1000) / ValueSpan);
        RECT Pill;
        if (Vertical)
        {
            const int Span = Channel.bottom - Channel.top;
            const int CenterX = (Groove.left + Groove.right) / 2;
            const int CenterY = Channel.top + (ValueOffset * Span + 500) / 1000;
            Pill.left = CenterX - ThumbLength / 2;
            Pill.right = Pill.left + ThumbLength;
            Pill.top = CenterY - ThumbBreadth / 2;
            Pill.bottom = Pill.top + ThumbBreadth;
        }
        else
        {
            const int Span = Channel.right - Channel.left;
            const int CenterX = Channel.left + (ValueOffset * Span + 500) / 1000;
            const int CenterY = (Groove.top + Groove.bottom) / 2;
            Pill.left = CenterX - ThumbBreadth / 2;
            Pill.right = Pill.left + ThumbBreadth;
            Pill.top = CenterY - ThumbLength / 2;
            Pill.bottom = Pill.top + ThumbLength;
        }
        ::InflateRect(&Pill, -1, -1);

        HPEN Pen = ::CreatePen(PS_SOLID, 1, Enabled ? Accent : Border);
        HBRUSH Brush = ::CreateSolidBrush(Enabled ? Accent : Surface);
        HGDIOBJ OldPen = ::SelectObject(hdc, Pen);
        HGDIOBJ OldBrush = ::SelectObject(hdc, Brush);
        ::RoundRect(hdc, Pill.left, Pill.top, Pill.right, Pill.bottom, 6, 6);
        ::SelectObject(hdc, OldBrush);
        ::SelectObject(hdc, OldPen);
        ::DeleteObject(Brush);
        ::DeleteObject(Pen);

        ::EndPaint(hWnd, &Paint);
        return 0;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// Statics with WS_BORDER are used as read-only value fields (for example the
// key names in the controller plugin). The native border is drawn with the
// light system edge colours, so replace both the field and its border with the
// palette and paint the text ourselves.
inline LRESULT CALLBACK BorderedStaticProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR /*uIDSubclass*/, DWORD_PTR /*dwRefData*/)
{
    if (uMsg == WM_ERASEBKGND)
    {
        return 1;
    }
    if (uMsg == WM_PAINT)
    {
        PAINTSTRUCT Paint;
        HDC hdc = ::BeginPaint(hWnd, &Paint);
        RECT Rect;
        ::GetClientRect(hWnd, &Rect);
        ::FillRect(hdc, &Rect, SurfaceBrush());

        // The input plugin puts this property on the value field it is
        // currently scanning for. Draw a two pixel accent frame so it stays
        // obvious which mapping is waiting for a key press, including during
        // the sequential "Setup" walk. Keep the property name in sync with
        // wtl-ScanButton.cpp.
        if (::GetPropW(hWnd, L"PJ64PlusScanHighlight") != nullptr)
        {
            RECT Highlight = Rect;
            ::FrameRect(hdc, &Highlight, AccentBrush());
            ::InflateRect(&Highlight, -1, -1);
            ::FrameRect(hdc, &Highlight, AccentBrush());
        }
        else
        {
            ::FrameRect(hdc, &Rect, BorderBrush());
        }

        wchar_t Label[512] = {0};
        ::GetWindowTextW(hWnd, Label, _countof(Label));

        HFONT Font = (HFONT)::SendMessageW(hWnd, WM_GETFONT, 0, 0);
        HGDIOBJ OldFont = ::SelectObject(hdc, Font != nullptr ? Font : ::GetStockObject(DEFAULT_GUI_FONT));

        RECT TextRect = Rect;
        ::InflateRect(&TextRect, -3, -1);
        ::SetBkMode(hdc, TRANSPARENT);
        ::SetTextColor(hdc, ::IsWindowEnabled(hWnd) ? Text : Muted);

        const LONG Style = (LONG)::GetWindowLongPtr(hWnd, GWL_STYLE);
        UINT Flags = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX;
        if ((Style & SS_CENTER) != 0)
        {
            Flags |= DT_CENTER;
        }
        else if ((Style & SS_RIGHT) != 0)
        {
            Flags |= DT_RIGHT;
        }
        else
        {
            Flags |= DT_LEFT;
        }
        ::DrawTextW(hdc, Label, -1, &TextRect, Flags);

        ::SelectObject(hdc, OldFont);
        ::EndPaint(hWnd, &Paint);
        return 0;
    }
    if (uMsg == WM_SETTEXT)
    {
        LRESULT Result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
        ::InvalidateRect(hWnd, nullptr, TRUE);
        return Result;
    }
    // Enabling/disabling the page (the controller "plugged in" check box) makes
    // Windows erase these value fields to the dialog background without asking
    // the subclass to repaint, so the boxes appear to vanish. Forward the
    // message first, then repaint the field with the palette.
    if (uMsg == WM_ENABLE)
    {
        LRESULT Result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
        ::RedrawWindow(hWnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
        return Result;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

inline LRESULT CALLBACK StaticFrameProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR /*uIDSubclass*/, DWORD_PTR /*dwRefData*/)
{
    if (uMsg == WM_ERASEBKGND)
    {
        return 1;
    }
    if (uMsg == WM_PAINT)
    {
        PAINTSTRUCT Paint;
        HDC hdc = ::BeginPaint(hWnd, &Paint);
        RECT Rect;
        ::GetClientRect(hWnd, &Rect);

        // Framed statics are used as separators and page placeholders. The
        // native frame colours stay light in dark mode, so redraw them with
        // the palette border instead. Only the frame is painted: a large
        // placeholder (IDC_SETTING_INFO) sits under the settings page and
        // must stay transparent, otherwise it erases the page controls.
        if (Rect.bottom - Rect.top <= 3)
        {
            ::FillRect(hdc, &Rect, BackgroundBrush());
            RECT Line = Rect;
            Line.bottom = Line.top + 1;
            ::FillRect(hdc, &Line, BorderBrush());
        }
        else if (Rect.right - Rect.left <= 3)
        {
            ::FillRect(hdc, &Rect, BackgroundBrush());
            RECT Line = Rect;
            Line.right = Line.left + 1;
            ::FillRect(hdc, &Line, BorderBrush());
        }
        else
        {
            ::FrameRect(hdc, &Rect, BorderBrush());
        }

        ::EndPaint(hWnd, &Paint);
        return 0;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// TreeView and ListView keep a system client edge (WS_EX_CLIENTEDGE), which
// stays light in dark mode. Keep its geometry but replace the non-client
// painting with the palette border so the frame matches the rest of PJ64Plus.
inline void PaintScrollArrow(HDC hdc, const RECT & Button, bool Horizontal, bool Forward, bool Disabled)
{
    const COLORREF Color = Disabled ? Border : Muted;
    HBRUSH Brush = ::CreateSolidBrush(Color);
    HPEN Pen = ::CreatePen(PS_SOLID, 1, Color);
    HGDIOBJ OldBrush = ::SelectObject(hdc, Brush);
    HGDIOBJ OldPen = ::SelectObject(hdc, Pen);

    const int CenterX = (Button.left + Button.right) / 2;
    const int CenterY = (Button.top + Button.bottom) / 2;
    POINT Points[3];
    if (Horizontal)
    {
        if (Forward)
        {
            Points[0].x = CenterX - 2;
            Points[0].y = CenterY - 4;
            Points[1].x = CenterX - 2;
            Points[1].y = CenterY + 4;
            Points[2].x = CenterX + 3;
            Points[2].y = CenterY;
        }
        else
        {
            Points[0].x = CenterX + 2;
            Points[0].y = CenterY - 4;
            Points[1].x = CenterX + 2;
            Points[1].y = CenterY + 4;
            Points[2].x = CenterX - 3;
            Points[2].y = CenterY;
        }
    }
    else
    {
        if (Forward)
        {
            Points[0].x = CenterX - 4;
            Points[0].y = CenterY - 2;
            Points[1].x = CenterX + 4;
            Points[1].y = CenterY - 2;
            Points[2].x = CenterX;
            Points[2].y = CenterY + 3;
        }
        else
        {
            Points[0].x = CenterX - 4;
            Points[0].y = CenterY + 2;
            Points[1].x = CenterX + 4;
            Points[1].y = CenterY + 2;
            Points[2].x = CenterX;
            Points[2].y = CenterY - 3;
        }
    }
    ::Polygon(hdc, Points, 3);

    ::SelectObject(hdc, OldBrush);
    ::SelectObject(hdc, OldPen);
    ::DeleteObject(Brush);
    ::DeleteObject(Pen);
}

// Paints one scroll bar into the given rectangle using the PJ64Plus palette.
// Shared by the non-client fallback and the click-through overlay window.
inline void PaintScrollBarPixels(HDC hdc, const RECT & Bar, const SCROLLBARINFO & Info, bool Horizontal)
{
    const bool Disabled = (Info.rgstate[0] & STATE_SYSTEM_UNAVAILABLE) != 0;
    const int ButtonSize = Info.dxyLineButton > 0 ? Info.dxyLineButton : 17;

    ::FillRect(hdc, &Bar, SurfaceBrush());
    RECT Edge = Bar;
    ::FrameRect(hdc, &Edge, BorderBrush());

    RECT Start = Bar;
    RECT End = Bar;
    if (Horizontal)
    {
        Start.right = Start.left + ButtonSize;
        End.left = End.right - ButtonSize;
    }
    else
    {
        Start.bottom = Start.top + ButtonSize;
        End.top = End.bottom - ButtonSize;
    }
    PaintScrollArrow(hdc, Start, Horizontal, false, Disabled);
    PaintScrollArrow(hdc, End, Horizontal, true, Disabled);

    RECT Thumb;
    if (Horizontal)
    {
        Thumb.left = Bar.left + Info.xyThumbTop;
        Thumb.right = Bar.left + Info.xyThumbBottom;
        Thumb.top = Bar.top + 1;
        Thumb.bottom = Bar.bottom - 1;
    }
    else
    {
        Thumb.top = Bar.top + Info.xyThumbTop;
        Thumb.bottom = Bar.top + Info.xyThumbBottom;
        Thumb.left = Bar.left + 1;
        Thumb.right = Bar.right - 1;
    }
    if (Thumb.right > Thumb.left && Thumb.bottom > Thumb.top)
    {
        ::FillRect(hdc, &Thumb, TickBrush());
        ::FrameRect(hdc, &Thumb, BorderBrush());
    }
}

// comctl32 paints the scroll bars of classic common controls itself and does
// not route them through the owner's WM_NCPAINT. Draw the palette scroll bar
// on top of the non-client band so the thumb and arrows stay visible and dark
// until the overlay window takes over.
inline void PaintScrollBar(HWND hWnd, HDC hdc, LONG ObjectId)
{
    SCROLLBARINFO Info;
    ZeroMemory(&Info, sizeof(Info));
    Info.cbSize = sizeof(Info);
    if (!::GetScrollBarInfo(hWnd, ObjectId, &Info))
    {
        return;
    }
    if ((Info.rgstate[0] & (STATE_SYSTEM_INVISIBLE | STATE_SYSTEM_OFFSCREEN)) != 0)
    {
        return;
    }

    RECT WindowRect;
    ::GetWindowRect(hWnd, &WindowRect);
    RECT Bar = Info.rcScrollBar;
    ::OffsetRect(&Bar, -WindowRect.left, -WindowRect.top);
    if (Bar.right <= Bar.left || Bar.bottom <= Bar.top)
    {
        return;
    }

    PaintScrollBarPixels(hdc, Bar, Info, ObjectId == OBJID_HSCROLL);
}

// The native common-control scroll bar cannot be custom drawn: comctl32 paints
// it directly while the user interacts with it, which makes any colour set in
// WM_NCPAINT flash back to the system scroll bar. Instead a small click-through
// child window is placed exactly on top of the native scroll bar. It paints the
// PJ64Plus palette and forwards all input to the native scroll bar underneath,
// so scrolling keeps working while the system colours stay hidden.
struct ScrollOverlayState
{
    HWND Owner;
    bool Horizontal;
    bool HasGeometry;
    bool Visible;
    RECT Geometry;
    int ThumbTop;
    int ThumbBottom;
    bool Disabled;
};

const UINT ScrollOverlayUpdate = WM_APP + 0x51;

inline void PositionScrollOverlay(HWND hOverlay, ScrollOverlayState * State)
{
    if (State == nullptr)
    {
        return;
    }

    const LONG ObjectId = State->Horizontal ? OBJID_HSCROLL : OBJID_VSCROLL;
    SCROLLBARINFO Info;
    ZeroMemory(&Info, sizeof(Info));
    Info.cbSize = sizeof(Info);
    if (!::IsWindow(State->Owner) || !::GetScrollBarInfo(State->Owner, ObjectId, &Info) ||
        (Info.rgstate[0] & (STATE_SYSTEM_INVISIBLE | STATE_SYSTEM_OFFSCREEN)) != 0)
    {
        if (State->Visible)
        {
            State->Visible = false;
            ::ShowWindow(hOverlay, SW_HIDE);
        }
        return;
    }

    HWND Parent = ::GetParent(State->Owner);
    if (Parent == nullptr)
    {
        return;
    }

    POINT Points[2] = {{Info.rcScrollBar.left, Info.rcScrollBar.top},
                       {Info.rcScrollBar.right, Info.rcScrollBar.bottom}};
    ::MapWindowPoints(HWND_DESKTOP, Parent, Points, 2);
    RECT Geometry = {Points[0].x, Points[0].y, Points[1].x, Points[1].y};
    if (Geometry.right <= Geometry.left || Geometry.bottom <= Geometry.top)
    {
        if (State->Visible)
        {
            State->Visible = false;
            ::ShowWindow(hOverlay, SW_HIDE);
        }
        return;
    }

    const bool Disabled = (Info.rgstate[0] & STATE_SYSTEM_UNAVAILABLE) != 0;
    const bool GeometryChanged = !State->HasGeometry ||
                                 Geometry.left != State->Geometry.left || Geometry.top != State->Geometry.top ||
                                 Geometry.right != State->Geometry.right || Geometry.bottom != State->Geometry.bottom;

    if (GeometryChanged || !State->Visible)
    {
        State->Geometry = Geometry;
        State->HasGeometry = true;
        State->Visible = true;
        State->ThumbTop = Info.xyThumbTop;
        State->ThumbBottom = Info.xyThumbBottom;
        State->Disabled = Disabled;
        ::SetWindowPos(hOverlay, HWND_TOP, Geometry.left, Geometry.top,
                       Geometry.right - Geometry.left, Geometry.bottom - Geometry.top,
                       SWP_NOACTIVATE | SWP_SHOWWINDOW);
        ::InvalidateRect(hOverlay, nullptr, FALSE);
        return;
    }

    if (Info.xyThumbTop != State->ThumbTop || Info.xyThumbBottom != State->ThumbBottom ||
        Disabled != State->Disabled)
    {
        State->ThumbTop = Info.xyThumbTop;
        State->ThumbBottom = Info.xyThumbBottom;
        State->Disabled = Disabled;
        ::InvalidateRect(hOverlay, nullptr, FALSE);
    }
}

inline void PaintScrollOverlay(HWND hOverlay, ScrollOverlayState * State)
{
    PAINTSTRUCT Paint;
    HDC hdc = ::BeginPaint(hOverlay, &Paint);
    RECT Client;
    ::GetClientRect(hOverlay, &Client);
    ::FillRect(hdc, &Client, SurfaceBrush());

    SCROLLBARINFO Info;
    ZeroMemory(&Info, sizeof(Info));
    Info.cbSize = sizeof(Info);
    const LONG ObjectId = State->Horizontal ? OBJID_HSCROLL : OBJID_VSCROLL;
    if (::GetScrollBarInfo(State->Owner, ObjectId, &Info))
    {
        PaintScrollBarPixels(hdc, Client, Info, State->Horizontal);
    }
    ::EndPaint(hOverlay, &Paint);
}

inline LRESULT CALLBACK ScrollOverlayProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

inline void EnsureScrollOverlayClass()
{
    static bool Registered = false;
    if (Registered)
    {
        return;
    }

    WNDCLASSEXW WindowClass;
    ZeroMemory(&WindowClass, sizeof(WindowClass));
    WindowClass.cbSize = sizeof(WindowClass);
    WindowClass.style = CS_HREDRAW | CS_VREDRAW;
    WindowClass.lpfnWndProc = ScrollOverlayProc;
    WindowClass.hInstance = ::GetModuleHandleW(nullptr);
    WindowClass.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
    WindowClass.lpszClassName = L"PJ64PlusScrollOverlay";
    ::RegisterClassExW(&WindowClass);
    Registered = true;
}

inline LRESULT CALLBACK ScrollOverlayProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    ScrollOverlayState * State = (ScrollOverlayState *)::GetWindowLongPtrW(hWnd, GWLP_USERDATA);
    switch (uMsg)
    {
    case WM_NCHITTEST:
        // Forward mouse input to the native scroll bar underneath.
        return HTTRANSPARENT;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        if (State != nullptr)
        {
            PaintScrollOverlay(hWnd, State);
        }
        else
        {
            PAINTSTRUCT Paint;
            ::BeginPaint(hWnd, &Paint);
            ::EndPaint(hWnd, &Paint);
        }
        return 0;
    case ScrollOverlayUpdate:
        PositionScrollOverlay(hWnd, State);
        return 0;
    case WM_TIMER:
        if (wParam == 1)
        {
            PositionScrollOverlay(hWnd, State);
        }
        return 0;
    case WM_CREATE:
        ::SetTimer(hWnd, 1, 50, nullptr);
        return 0;
    case WM_NCDESTROY:
        ::KillTimer(hWnd, 1);
        if (State != nullptr)
        {
            if (::IsWindow(State->Owner))
            {
                ::RemovePropW(State->Owner, State->Horizontal ? L"PJ64PlusScrollOverlayH" : L"PJ64PlusScrollOverlayV");
            }
            delete State;
            ::SetWindowLongPtrW(hWnd, GWLP_USERDATA, 0);
        }
        return 0;
    default:
        return ::DefWindowProcW(hWnd, uMsg, wParam, lParam);
    }
}

inline void AttachScrollOverlays(HWND hWnd)
{
    if (::GetPropW(hWnd, L"PJ64PlusScrollOverlayH") != nullptr)
    {
        return;
    }

    // The overlay clips the native scroll bar out, but only while the control
    // itself clips against siblings that are above it.
    const LONG_PTR Style = ::GetWindowLongPtrW(hWnd, GWL_STYLE);
    if ((Style & WS_CLIPSIBLINGS) == 0)
    {
        ::SetWindowLongPtrW(hWnd, GWL_STYLE, Style | WS_CLIPSIBLINGS);
        ::SetWindowPos(hWnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    }

    EnsureScrollOverlayClass();
    HWND Parent = ::GetParent(hWnd);
    if (Parent == nullptr)
    {
        return;
    }

    for (int Index = 0; Index < 2; ++Index)
    {
        const bool Horizontal = Index == 0;
        ScrollOverlayState * State = new ScrollOverlayState();
        ZeroMemory(State, sizeof(*State));
        State->Owner = hWnd;
        State->Horizontal = Horizontal;
        State->ThumbTop = -1;
        State->ThumbBottom = -1;

        HWND Overlay = ::CreateWindowExW(0, L"PJ64PlusScrollOverlay", L"", WS_CHILD | WS_CLIPSIBLINGS,
                                         0, 0, 0, 0, Parent, nullptr, ::GetModuleHandleW(nullptr), nullptr);
        if (Overlay == nullptr)
        {
            delete State;
            continue;
        }

        ::SetWindowLongPtrW(Overlay, GWLP_USERDATA, (LONG_PTR)State);
        ::SetPropW(hWnd, Horizontal ? L"PJ64PlusScrollOverlayH" : L"PJ64PlusScrollOverlayV", (HANDLE)Overlay);
        PositionScrollOverlay(Overlay, State);
    }
}

inline void UpdateScrollOverlays(HWND hWnd)
{
    HWND Overlay = (HWND)::GetPropW(hWnd, L"PJ64PlusScrollOverlayH");
    if (Overlay != nullptr)
    {
        ::SendMessageW(Overlay, ScrollOverlayUpdate, 0, 0);
    }
    Overlay = (HWND)::GetPropW(hWnd, L"PJ64PlusScrollOverlayV");
    if (Overlay != nullptr)
    {
        ::SendMessageW(Overlay, ScrollOverlayUpdate, 0, 0);
    }
}

inline LRESULT CALLBACK EditScrollFrameProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR /*uIDSubclass*/, DWORD_PTR /*dwRefData*/)
{
    if (uMsg == WM_NCDESTROY)
    {
        HWND Overlay = (HWND)::GetPropW(hWnd, L"PJ64PlusScrollOverlayH");
        if (Overlay != nullptr)
        {
            ::DestroyWindow(Overlay);
        }
        Overlay = (HWND)::GetPropW(hWnd, L"PJ64PlusScrollOverlayV");
        if (Overlay != nullptr)
        {
            ::DestroyWindow(Overlay);
        }
        return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
    }

    // The overlay polls as a fallback, but reacting to scrolling keeps the
    // thumb in sync while the user drags the bar or the caret scrolls the text.
    switch (uMsg)
    {
    case WM_SIZE:
    case WM_WINDOWPOSCHANGED:
    case WM_MOUSEWHEEL:
    case WM_VSCROLL:
    case WM_HSCROLL:
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    {
        const LRESULT Result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
        UpdateScrollOverlays(hWnd);
        return Result;
    }
    default:
        break;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

inline LRESULT CALLBACK ListTreeFrameProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR /*uIDSubclass*/, DWORD_PTR /*dwRefData*/)
{
    if (uMsg == WM_NCPAINT)
    {
        HDC hdc = ::GetWindowDC(hWnd);
        if (hdc != nullptr)
        {
            RECT WindowRect;
            ::GetWindowRect(hWnd, &WindowRect);
            const int WindowW = WindowRect.right - WindowRect.left;
            const int WindowH = WindowRect.bottom - WindowRect.top;

            POINT ClientOrigin = {0, 0};
            ::ClientToScreen(hWnd, &ClientOrigin);
            const int OffsetX = ClientOrigin.x - WindowRect.left;
            const int OffsetY = ClientOrigin.y - WindowRect.top;

            RECT ClientRect;
            ::GetClientRect(hWnd, &ClientRect);
            const int RightEdge = OffsetX + ClientRect.right;
            const int BottomEdge = OffsetY + ClientRect.bottom;

            HBRUSH Edge = BorderBrush();
            RECT Band = {0, 0, WindowW, OffsetY};
            ::FillRect(hdc, &Band, Edge);
            Band = {0, BottomEdge, WindowW, WindowH};
            ::FillRect(hdc, &Band, Edge);
            Band = {0, OffsetY, OffsetX, BottomEdge};
            ::FillRect(hdc, &Band, Edge);
            Band = {RightEdge, OffsetY, WindowW, BottomEdge};
            ::FillRect(hdc, &Band, Edge);

            PaintScrollBar(hWnd, hdc, OBJID_HSCROLL);
            PaintScrollBar(hWnd, hdc, OBJID_VSCROLL);

            ::ReleaseDC(hWnd, hdc);
        }
        return 0;
    }

    if (uMsg == WM_NCDESTROY)
    {
        HWND Overlay = (HWND)::GetPropW(hWnd, L"PJ64PlusScrollOverlayH");
        if (Overlay != nullptr)
        {
            ::DestroyWindow(Overlay);
        }
        Overlay = (HWND)::GetPropW(hWnd, L"PJ64PlusScrollOverlayV");
        if (Overlay != nullptr)
        {
            ::DestroyWindow(Overlay);
        }
        return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
    }

    // The overlay follows the control when it scrolls, resizes or changes its
    // scroll ranges. The overlay itself polls as a fallback, but reacting to
    // these messages keeps the thumb in sync while dragging.
    switch (uMsg)
    {
    case WM_SIZE:
    case WM_WINDOWPOSCHANGED:
    case WM_MOUSEWHEEL:
    case WM_VSCROLL:
    case WM_HSCROLL:
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    {
        const LRESULT Result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
        UpdateScrollOverlays(hWnd);
        return Result;
    }
    default:
        break;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// Group boxes act as backgrounds. Their custom painter clears the whole
// client to hide the native frame the common control redraws whenever the
// label changes, so they must sit below the controls they surround. Collect
// them during enumeration and lower them afterwards; reordering windows while
// EnumChildWindows is walking the Z order could skip siblings.
inline std::vector<HWND> & PendingGroupBoxes()
{
    static std::vector<HWND> List;
    return List;
}

inline void ThemeControl(HWND hWnd)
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
        // Multiline notes have a native scroll bar that keeps painting in the
        // system colours even with the control theme removed. Cover it with the
        // same click-through overlay used by the tree and list views.
        const LONG_PTR Style = ::GetWindowLongPtr(hWnd, GWL_STYLE);
        if ((Style & (WS_VSCROLL | WS_HSCROLL)) != 0)
        {
            ::SetWindowSubclass(hWnd, EditScrollFrameProc, 9, 0);
            AttachScrollOverlays(hWnd);
        }
    }
    else if (Length > 0 && _wcsicmp(ClassName, L"ComboBox") == 0)
    {
        // A CBS_DROPDOWNLIST paints its static button area with system colors
        // and ignores WM_CTLCOLOR*. Take over its painting entirely.
        ::SetWindowSubclass(hWnd, ComboBoxProc, 2, 0);
    }
    else if (Length > 0 && _wcsicmp(ClassName, L"msctls_trackbar32") == 0)
    {
        // Themed trackbars lose their groove and thumb on the dark face;
        // paint the slider ourselves instead.
        DisableControlTheme(hWnd);
        // WS_BORDER, WS_EX_STATICEDGE and WS_EX_CLIENTEDGE all draw their
        // frame in the system edge colours, which stay light in dark mode.
        // Drop every one of them so the custom painter fills the whole
        // control instead of leaving a white/grey ring around it.
        const LONG_PTR Style = ::GetWindowLongPtr(hWnd, GWL_STYLE);
        const LONG_PTR ExStyle = ::GetWindowLongPtr(hWnd, GWL_EXSTYLE);
        const LONG_PTR EdgeStyles = WS_EX_STATICEDGE | WS_EX_CLIENTEDGE;
        ::SetWindowLongPtr(hWnd, GWL_STYLE, Style & ~WS_BORDER);
        ::SetWindowLongPtr(hWnd, GWL_EXSTYLE, ExStyle & ~EdgeStyles);
        if ((Style & WS_BORDER) != 0 || (ExStyle & EdgeStyles) != 0)
        {
            ::SetWindowPos(hWnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
        }
        ::SetWindowSubclass(hWnd, TrackBarProc, 6, 0);
    }
    else if (Length > 0 && _wcsicmp(ClassName, L"Button") == 0)
    {
        // Push buttons and BS_PUSHLIKE radio buttons keep a light system face
        // even with DarkMode_Explorer; draw them in the theme palette instead.
        // WS_EX_STATICEDGE/WS_EX_CLIENTEDGE add a light non-client border that
        // would remain visible around the custom-painted button (the small
        // mapping buttons in the controller plugin look like empty squares
        // because of it), so drop those styles before subclassing.
        const LONG_PTR Style = ::GetWindowLongPtr(hWnd, GWL_STYLE);
        const LONG_PTR ExStyle = ::GetWindowLongPtr(hWnd, GWL_EXSTYLE);
        const LONG_PTR EdgeStyles = WS_EX_STATICEDGE | WS_EX_CLIENTEDGE;
        // Only group boxes need WS_CLIPSIBLINGS: it keeps their full-client
        // clear from covering the controls inside the group when the common
        // control redraws the frame on a label change. Applying it to ordinary
        // push buttons makes Windows clip the small mapping buttons against the
        // group box above them, so they never paint and look missing.
        LONG_PTR NewStyle = Style & ~(LONG_PTR)WS_BORDER;
        const bool IsGroupBox = (Style & BS_TYPEMASK) == BS_GROUPBOX;
        if (IsGroupBox)
        {
            NewStyle |= WS_CLIPSIBLINGS;
        }
        ::SetWindowLongPtr(hWnd, GWL_STYLE, NewStyle);
        ::SetWindowLongPtr(hWnd, GWL_EXSTYLE, ExStyle & ~EdgeStyles);
        ::SetWindowPos(hWnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
        ::SetWindowSubclass(hWnd, ButtonProc, 3, 0);
        if (IsGroupBox)
        {
            PendingGroupBoxes().push_back(hWnd);
        }
    }
    else if (Length > 0 && _wcsicmp(ClassName, L"SysTabControl32") == 0)
    {
        // The tab visual style has no dark variant, so drop the theme and use
        // the classic control with our own colours.
        DisableControlTheme(hWnd);
        ::SendMessageW(hWnd, CCM_SETBKCOLOR, 0, (LPARAM)Background);
        ::SetWindowSubclass(hWnd, TabProc, 5, 0);
    }
    else if (Length > 0 && _wcsicmp(ClassName, L"SysTreeView32") == 0)
    {
        ApplyDarkExplorerTheme(hWnd);
        ::SendMessageW(hWnd, TVM_SETBKCOLOR, 0, (LPARAM)Background);
        ::SendMessageW(hWnd, TVM_SETTEXTCOLOR, 0, (LPARAM)Text);
        ::SendMessageW(hWnd, TVM_SETLINECOLOR, 0, (LPARAM)Border);
        ::SendMessageW(hWnd, TVM_SETINSERTMARKCOLOR, 0, (LPARAM)Accent);
        ::SetWindowSubclass(hWnd, ListTreeFrameProc, 8, 0);
        AttachScrollOverlays(hWnd);
        ::RedrawWindow(hWnd, nullptr, nullptr, RDW_FRAME | RDW_INVALIDATE);
    }
    else if (Length > 0 && _wcsicmp(ClassName, L"SysListView32") == 0)
    {
        ApplyDarkExplorerTheme(hWnd);
        ::SendMessageW(hWnd, LVM_SETBKCOLOR, 0, (LPARAM)Background);
        ::SendMessageW(hWnd, LVM_SETTEXTBKCOLOR, 0, (LPARAM)Background);
        ::SendMessageW(hWnd, LVM_SETTEXTCOLOR, 0, (LPARAM)Text);
        ::SetWindowSubclass(hWnd, ListTreeFrameProc, 8, 0);
        AttachScrollOverlays(hWnd);
        ::RedrawWindow(hWnd, nullptr, nullptr, RDW_FRAME | RDW_INVALIDATE);
    }
    else if (Length > 0 && _wcsicmp(ClassName, L"Static") == 0)
    {
        // Etched/black/gray frames and SS_SUNKEN are drawn with the system
        // 3D colours, which stay white in dark mode. Drop the frame bits and
        // paint the separator or placeholder ourselves.
        const LONG_PTR Style = ::GetWindowLongPtr(hWnd, GWL_STYLE);
        const LONG_PTR Type = Style & SS_TYPEMASK;
        const LONG_PTR ExStyle = ::GetWindowLongPtr(hWnd, GWL_EXSTYLE);
        const LONG_PTR EdgeStyles = WS_EX_STATICEDGE | WS_EX_CLIENTEDGE;
        if (Type == SS_BLACKFRAME || Type == SS_GRAYFRAME || Type == SS_WHITEFRAME ||
            Type == SS_ETCHEDHORZ || Type == SS_ETCHEDVERT || Type == SS_ETCHEDFRAME ||
            (Style & SS_SUNKEN) != 0)
        {
            // The 3D frame styles also come with a raised system edge
            // (WS_EX_STATICEDGE), which would still draw a light border around
            // the control even after the frame itself is replaced.
            ::SetWindowLongPtr(hWnd, GWL_STYLE, Style & ~(LONG_PTR)SS_TYPEMASK & ~(LONG_PTR)SS_SUNKEN);
            ::SetWindowLongPtr(hWnd, GWL_EXSTYLE, ExStyle & ~EdgeStyles);
            ::SetWindowPos(hWnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
            ::SetWindowSubclass(hWnd, StaticFrameProc, 7, 0);
        }
        else if ((Style & WS_BORDER) != 0 || (ExStyle & EdgeStyles) != 0)
        {
            // Read-only value fields (the controller plugin key boxes) keep a
            // native light border even when the parent returns a dark brush.
            // The resource compiler turns their WS_BORDER into WS_EX_CLIENTEDGE
            // on some Windows versions, so drop both styles and paint the whole
            // field ourselves.
            ::SetWindowLongPtr(hWnd, GWL_STYLE, Style & ~(LONG_PTR)WS_BORDER);
            ::SetWindowLongPtr(hWnd, GWL_EXSTYLE, ExStyle & ~EdgeStyles);
            ::SetWindowPos(hWnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
            ::SetWindowSubclass(hWnd, BorderedStaticProc, 10, 0);
        }
    }
    else
    {
        SetDarkControl(hWnd);
    }
}

inline BOOL CALLBACK ThemeChildProc(HWND hWnd, LPARAM /*Param*/)
{
    ThemeControl(hWnd);
    return TRUE;
}

inline void ThemeControls(HWND hWnd)
{
    SetDarkControl(hWnd);
    PendingGroupBoxes().clear();
    ::EnumChildWindows(hWnd, ThemeChildProc, 0);
    // Keep every group box below the controls it surrounds so its full-client
    // clear can never paint over a sibling (for example the small key-mapping
    // buttons in the controller plugin).
    for (HWND GroupBox : PendingGroupBoxes())
    {
        ::SetWindowPos(GroupBox, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    PendingGroupBoxes().clear();
    // Custom-painted children (trackbars) have already drawn their native
    // face by the time the subclass is attached; make sure they repaint once.
    ::RedrawWindow(hWnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

// Static labels, edit boxes and list boxes are painted by the parent through
// WM_CTLCOLOR*. A single subclass keeps every settings page in the palette
// without touching the individual WTL message maps.
inline LRESULT CALLBACK DialogCtlColorProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR /*uIDSubclass*/, DWORD_PTR /*dwRefData*/)
{
    // ATL's dialog procedure forwards the client erase to DefWindowProc,
    // which uses the window class brush (the classic light COLOR_BTNFACE).
    // WM_CTLCOLORDLG alone therefore leaves settings pages and plugin
    // dialogs with a light background. Paint the client ourselves so every
    // themed dialog gets the PJ64Plus background, including child pages.
    if (uMsg == WM_ERASEBKGND)
    {
        HDC hdc = (HDC)wParam;
        if (hdc != nullptr)
        {
            RECT Rect;
            ::GetClientRect(hWnd, &Rect);
            ::FillRect(hdc, &Rect, BackgroundBrush());
        }
        return 1;
    }
    switch (uMsg)
    {
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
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
    // Dialogs and property-sheet pages erase their whole client with the
    // background brush. Without WS_CLIPCHILDREN that erase paints over child
    // controls and leaves them looking missing until something invalidates
    // them again (for example the controller mapping buttons after the plugin
    // destroys its scan overlay).
    const LONG_PTR Style = ::GetWindowLongPtrW(hWnd, GWL_STYLE);
    if ((Style & WS_CLIPCHILDREN) == 0)
    {
        ::SetWindowLongPtrW(hWnd, GWL_STYLE, Style | WS_CLIPCHILDREN);
    }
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

// Plugin configuration dialogs are owned by separate DLLs, but they are
// created on this thread. A short-lived CBT hook lets the shell theme each
// dialog and property-sheet page as it appears.
inline LRESULT CALLBACK PluginDialogInitProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR /*uIDSubclass*/, DWORD_PTR /*dwRefData*/)
{
    if (uMsg == WM_INITDIALOG)
    {
        ThemeDialog(hWnd);
        if ((::GetWindowLongPtrW(hWnd, GWL_STYLE) & WS_CHILD) == 0)
        {
            SetDarkCaption(hWnd);
        }
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

inline HHOOK & PluginDialogHook(void)
{
    static HHOOK Hook = nullptr;
    return Hook;
}

inline bool IsDialogWindow(HWND hWnd)
{
    wchar_t ClassName[64] = {0};
    return hWnd != nullptr && ::GetClassNameW(hWnd, ClassName, _countof(ClassName)) > 0 &&
           _wcsicmp(ClassName, L"#32770") == 0;
}

inline LRESULT CALLBACK PluginDialogCbtProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode == HCBT_CREATEWND)
    {
        HWND hWnd = (HWND)wParam;
        if (IsDialogWindow(hWnd))
        {
            ::SetWindowSubclass(hWnd, PluginDialogInitProc, 4, 0);
        }
    }
    else if (nCode == HCBT_ACTIVATE)
    {
        HWND hWnd = (HWND)wParam;
        if (IsDialogWindow(hWnd))
        {
            ThemeDialog(hWnd);
            if ((::GetWindowLongPtrW(hWnd, GWL_STYLE) & WS_CHILD) == 0)
            {
                SetDarkCaption(hWnd);
            }
        }
    }
    return ::CallNextHookEx(PluginDialogHook(), nCode, wParam, lParam);
}

// RAII guard around a plugin's configuration entry point.
class ScopedPluginDialogTheme
{
public:
    ScopedPluginDialogTheme() :
        m_OwnsHook(false)
    {
        EnableProcessDarkMode();
        if (PluginDialogHook() == nullptr)
        {
            PluginDialogHook() = ::SetWindowsHookExW(WH_CBT, PluginDialogCbtProc, nullptr, ::GetCurrentThreadId());
            m_OwnsHook = PluginDialogHook() != nullptr;
        }
    }

    ~ScopedPluginDialogTheme()
    {
        if (m_OwnsHook && PluginDialogHook() != nullptr)
        {
            ::UnhookWindowsHookEx(PluginDialogHook());
            PluginDialogHook() = nullptr;
        }
    }

private:
    bool m_OwnsHook;
    ScopedPluginDialogTheme(const ScopedPluginDialogTheme &);
    ScopedPluginDialogTheme & operator=(const ScopedPluginDialogTheme &);
};
} // namespace PJ64PlusTheme
