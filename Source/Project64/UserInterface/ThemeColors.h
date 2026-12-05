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
// Shell64 dark even when the user's Windows app mode is light.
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

    HBRUSH Fill = ::CreateSolidBrush(Checked ? Selection : Surface);
    ::FillRect(hdc, &Rect, Fill);
    ::DeleteObject(Fill);

    HBRUSH Edge = ::CreateSolidBrush((Checked || Focused) ? Accent : Border);
    ::FrameRect(hdc, &Rect, Edge);
    ::DeleteObject(Edge);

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
    if (uMsg == WM_PRINTCLIENT)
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
        const LONG Style = ::GetWindowLongPtr(hWnd, GWL_STYLE);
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
    // While the user drags the thumb the native control only repaints the
    // small strip it thinks changed, which leaves a trail of old pills
    // behind. Forward the input first so the position is updated, then
    // repaint the whole control.
    if (uMsg == WM_MOUSEMOVE || uMsg == WM_LBUTTONDOWN || uMsg == WM_LBUTTONUP ||
        uMsg == WM_LBUTTONDBLCLK || uMsg == WM_KEYDOWN || uMsg == WM_KEYUP ||
        uMsg == WM_MOUSEWHEEL || uMsg == WM_TIMER || uMsg == WM_CAPTURECHANGED)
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
        ::SetWindowSubclass(hWnd, ButtonProc, 3, 0);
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
        DisableControlTheme(hWnd);
        ::SendMessageW(hWnd, TVM_SETBKCOLOR, 0, (LPARAM)Background);
        ::SendMessageW(hWnd, TVM_SETTEXTCOLOR, 0, (LPARAM)Text);
        ::SendMessageW(hWnd, TVM_SETLINECOLOR, 0, (LPARAM)Border);
        ::SendMessageW(hWnd, TVM_SETINSERTMARKCOLOR, 0, (LPARAM)Accent);
    }
    else if (Length > 0 && _wcsicmp(ClassName, L"SysListView32") == 0)
    {
        DisableControlTheme(hWnd);
        ::SendMessageW(hWnd, LVM_SETBKCOLOR, 0, (LPARAM)Background);
        ::SendMessageW(hWnd, LVM_SETTEXTBKCOLOR, 0, (LPARAM)Background);
        ::SendMessageW(hWnd, LVM_SETTEXTCOLOR, 0, (LPARAM)Text);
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
    // Custom-painted children (trackbars) have already drawn their native
    // face by the time the subclass is attached; make sure they repaint once.
    ::RedrawWindow(hWnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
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
} // namespace Shell64Theme
