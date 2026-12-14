#include "stdafx.h"

#include "ThemeColors.h"
#include <Project64-core/AppInit.h>
#include <Project64\UserInterface\About.h>
#include <stdafx.h>

CAboutDlg::CAboutDlg()
{
}

LRESULT CAboutDlg::OnInitDialog(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL & /*bHandled*/)
{
    PJ64PlusTheme::SetDarkCaption(m_hWnd);
    PJ64PlusTheme::ThemeDialog(m_hWnd);

    m_Logo.SubclassWindow(GetDlgItem(IDC_BMP_LOGO));
    m_Logo.SetBitmap(MAKEINTRESOURCE(IDB_ABOUT_LOGO));

    stdstr AboutMsg = "PJ64+ is a free and open-source Nintendo 64 and 64DD emulator for Windows, built on the Project64 core. It combines the proven Project64 emulation core and plugin system with a redesigned shell: a cover-art library with grid and table views, quick search and region filters, favorites and recently played games, and a clean dark interface. The aim is to make your N64 collection easy to browse and play, without compromising the compatibility Project64 is known for.\n\n\n"
                      "None of this would exist without Project64. Our thanks go to the original Project64 developers and to everyone who has contributed to the core, plugins, documentation and compatibility database over the years.";

    CDC hDC = GetDC();
    float DPIScale = hDC.GetDeviceCaps(LOGPIXELSX) / 96.0f;
    LOGFONT lf = {0};
    CFontHandle(GetDlgItem(IDC_VERSION).GetFont()).GetLogFont(&lf);
    lf.lfHeight = (int)(16 * DPIScale);
    m_TextFont.CreateFontIndirect(&lf);
    lf.lfHeight = (int)(16 * DPIScale);
    lf.lfWeight += 200;
    m_BoldFont.CreateFontIndirect(&lf);

    SetWindowDetais(IDC_VERSION, IDC_BMP_LOGO, stdstr(AppVersion()).ToUTF16().c_str(), m_BoldFont);
    SetWindowDetais(IDC_ABOUT_PROJECT, IDC_VERSION, AboutMsg.ToUTF16().c_str(), m_TextFont);
    SetWindowDetais(IDC_THANKS_CORE, IDC_ABOUT_PROJECT, L"Honorable Mentions:", m_BoldFont, 22);
    SetWindowDetais(IDC_CORE_THANK_LIST, IDC_THANKS_CORE, L"Jabo, Smiff, Gent, Jahra!n, Witten, RadeonUser, Azimer, Shygoo, Frank, LuigiBlood, theboy181, Gonetz, BlueToonYoshi, Kimbjo, Melchior, retroben, AIO and krom.", m_TextFont, 0);
    SetWindowDetais(IDC_THANKYOU, IDC_CORE_THANK_LIST, L"PJ64+ is an independent fork and is not affiliated with or endorsed by the Project64 team.", m_BoldFont, 22);

    // The text above is reflowed at runtime, so place the Close button below
    // the last control and grow the dialog if the text ended up taller than
    // the template. Right-align it with the text column (the logo spans the
    // same width); the reflowed paragraph itself can measure narrower than
    // the column, which would pull the button away from the right edge.
    CWindow Column = GetDlgItem(IDC_BMP_LOGO);
    CWindow CloseButton = GetDlgItem(IDOK);
    CRect rcColumn, rcLast, rcButton, rcClient;
    Column.GetWindowRect(&rcColumn);
    ::MapWindowPoints(nullptr, m_hWnd, (LPPOINT)&rcColumn, 2);
    GetDlgItem(IDC_THANKYOU).GetWindowRect(&rcLast);
    ::MapWindowPoints(nullptr, m_hWnd, (LPPOINT)&rcLast, 2);
    CloseButton.GetWindowRect(&rcButton);
    ::MapWindowPoints(nullptr, m_hWnd, (LPPOINT)&rcButton, 2);

    const int Gap = (int)(8 * DPIScale);
    const int Top = rcLast.bottom + Gap;
    CloseButton.SetWindowPos(nullptr, rcColumn.right - rcButton.Width(), Top, 0, 0,
                             SWP_NOACTIVATE | SWP_NOSIZE | SWP_NOOWNERZORDER);

    GetClientRect(&rcClient);
    const int Needed = Top + rcButton.Height() + Gap;
    if (Needed > rcClient.Height())
    {
        CRect rcWindow;
        GetWindowRect(&rcWindow);
        SetWindowPos(nullptr, 0, 0, rcWindow.Width(), rcWindow.Height() + (Needed - rcClient.Height()),
                     SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOOWNERZORDER | SWP_NOZORDER);
    }

    return TRUE;
}

void CAboutDlg::SetWindowDetais(int nIDDlgItem, int nAboveIDDlgItem, const wchar_t * Text, const HFONT & font, int nGap)
{
    CWindow Wnd = GetDlgItem(nIDDlgItem);
    Wnd.SetWindowText(Text);
    Wnd.SetFont(font);

    CDC hDC = GetDC();
    float DPIScale = hDC.GetDeviceCaps(LOGPIXELSX) / 96.0f;
    hDC.SelectFont(font);

    CRect rcWin;
    Wnd.GetWindowRect(&rcWin);
    ::MapWindowPoints(nullptr, m_hWnd, (LPPOINT)&rcWin, 2);
    // Keep the template width so every text box lines up as one column; only
    // the height is recalculated for the reflowed text.
    const int Width = rcWin.Width();
    CRect rcCalc = rcWin;
    if (hDC.DrawText(Text, -1, &rcCalc, DT_LEFT | DT_CALCRECT | DT_WORDBREAK | DT_NOCLIP) > 0)
    {
        Wnd.SetWindowPos(nullptr, 0, 0, Width, rcCalc.Height(), SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOOWNERZORDER);
    }

    CWindow AboveWnd = GetDlgItem(nAboveIDDlgItem);
    AboveWnd.GetWindowRect(&rcWin);
    ::MapWindowPoints(nullptr, m_hWnd, (LPPOINT)&rcWin, 2);
    LONG Top = rcWin.bottom + (LONG)(nGap * DPIScale);

    Wnd.GetWindowRect(&rcWin);
    ::MapWindowPoints(nullptr, m_hWnd, (LPPOINT)&rcWin, 2);
    Wnd.SetWindowPos(nullptr, rcWin.left, Top, 0, 0, SWP_NOACTIVATE | SWP_NOSIZE | SWP_NOOWNERZORDER);
}

LRESULT CAboutDlg::OnColorStatic(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL & /*bHandled*/)
{
    return PJ64PlusTheme::CtlColor((HDC)wParam);
}

LRESULT CAboutDlg::OnColorDialog(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL & /*bHandled*/)
{
    return PJ64PlusTheme::CtlColor((HDC)wParam);
}

LRESULT CAboutDlg::OnEraseBackground(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL & /*bHandled*/)
{
    HDC dc = (HDC)wParam;
    if (dc != nullptr)
    {
        RECT rect;
        GetClientRect(&rect);
        FillRect(dc, &rect, PJ64PlusTheme::BackgroundBrush());
    }
    return TRUE;
}

LRESULT CAboutDlg::OnOkCmd(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL & /*bHandled*/)
{
    EndDialog(0);
    return TRUE;
}
