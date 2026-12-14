#include "stdafx.h"

#include "../ThemeColors.h"

BOOL CPartialGroupBox::Attach(HWND hWnd)
{
    ATLASSUME(m_hWnd == nullptr);
    ATLASSERT(::IsWindow(hWnd));

    // Allocate the thunk structure here, where we can fail gracefully

    BOOL result = m_thunk.Init(GetWindowProc(), this);
    if (result == FALSE)
    {
        return FALSE;
    }
    WNDPROC pProc = m_thunk.GetWNDPROC();
    WNDPROC pfnWndProc = (WNDPROC)::SetWindowLongPtr(hWnd, GWLP_WNDPROC, (LONG_PTR)pProc);
    if (pfnWndProc == nullptr)
        return FALSE;
    m_pfnSuperWindowProc = pfnWndProc;
    m_hWnd = hWnd;
    return TRUE;
}

BOOL CPartialGroupBox::AttachToDlgItem(HWND parent, UINT dlgID)
{
    return Attach(::GetDlgItem(parent, dlgID));
}

BOOL CPartialGroupBox::OnEraseBkgnd(HDC hDC)
{
    // The dialog page erases its background with WS_CLIPCHILDREN, so the
    // rectangle this group box covers is skipped. When the interior stays
    // transparent the pixels of the page that was shown before are never
    // cleared and the old page shows through the new one. Clear the client
    // with the PJ64Plus background instead of the native button face. Group
    // boxes are kept at the bottom of the z-order and carry WS_CLIPSIBLINGS,
    // so this cannot paint over the controls that sit inside the group.
    if (hDC != nullptr)
    {
        CRect Client;
        GetClientRect(Client);
        ::FillRect(hDC, Client, PJ64PlusTheme::BackgroundBrush());
    }
    return TRUE;
}

void CPartialGroupBox::Draw3dLine(CPaintDC & dc, LPCRECT lpRect, COLORREF clrTopLeft, COLORREF /*clrBottomRight*/)
{
    int x = lpRect->left;
    int y = lpRect->top;
    int cx = lpRect->right - lpRect->left;
    //int cy = lpRect->bottom - lpRect->top;

    dc.FillSolidRect(x, y, cx - 1, 1, clrTopLeft);
    //dc.FillSolidRect(x, y, 1, cy - 1, clrTopLeft);
    //dc.FillSolidRect(x + cx, y, -1, cy, clrBottomRight);
    //dc.FillSolidRect(x, y + cy, cx, -1, clrBottomRight);
}

void CPartialGroupBox::OnPaint(HDC /*hDC*/)
{
    CPaintDC dc(m_hWnd);

    // Paint group box manually
    CRect controlrect;
    GetClientRect(controlrect);

    // Clear the interior with the page background. The parent page erases its
    // client with WS_CLIPCHILDREN, so without this the area covered by the
    // group box keeps the pixels of the previously shown page. WS_CLIPSIBLINGS
    // keeps the fill from covering the controls that sit inside the group.
    dc.FillRect(controlrect, PJ64PlusTheme::BackgroundBrush());

    CFontHandle font = GetFont();

    dc.SelectFont(font);
    dc.SetMapMode(MM_TEXT);
    dc.SetBkMode(TRANSPARENT);
    dc.SetTextColor(PJ64PlusTheme::Muted);

    stdstr grptext = GetCWindowText(m_hWnd);
    CRect fontsizerect(0, 0, 0, 0);
    dc.DrawText(grptext.ToUTF16().c_str(), -1, fontsizerect, DT_SINGLELINE | DT_LEFT | DT_CALCRECT);

    CRect framerect(controlrect);
    framerect.top += (fontsizerect.Height()) / 2;
    long Style = GetStyle();

    // The native 3D edge colours stay light in dark mode; use the palette
    // border instead so the separator above the controls matches PJ64Plus.
    if ((Style & 0xF000) == BS_FLAT)
    {
        dc.Draw3dRect(framerect, PJ64PlusTheme::Border, PJ64PlusTheme::Border);
        framerect.DeflateRect(1, 1);
        dc.Draw3dRect(framerect, PJ64PlusTheme::Border, PJ64PlusTheme::Border);
    }
    else
    {
        Draw3dLine(dc, framerect, PJ64PlusTheme::Border, PJ64PlusTheme::Border);
        framerect.DeflateRect(1, 1);
        Draw3dLine(dc, framerect, PJ64PlusTheme::Border, PJ64PlusTheme::Border);
    }

    if (!grptext.empty())
    {
        CRect fontrect(controlrect);
        fontrect.bottom = controlrect.top + fontsizerect.Height();

        if ((Style & 0xF00) == BS_RIGHT)
        {
            fontrect.right -= 6;
            fontrect.left = fontrect.right - fontsizerect.Width();
        }
        else if ((Style & 0xF00) == BS_CENTER)
        {
            fontrect.left += (controlrect.Width() - fontsizerect.Width()) / 2;
            fontrect.right = fontrect.left + fontsizerect.Width();
        }
        else //BS_LEFT or default
        {
            fontrect.left += 6;
            fontrect.right = fontrect.left + fontsizerect.Width();
        }

        fontrect.InflateRect(2, 0);
        dc.FillRect(fontrect, PJ64PlusTheme::BackgroundBrush());
        fontrect.DeflateRect(2, 0);

        // Draw caption
        dc.SetBkMode(TRANSPARENT);
        dc.SetTextColor(PJ64PlusTheme::Muted);

        dc.DrawText(grptext.ToUTF16().c_str(), -1, fontrect, DT_SINGLELINE | DT_LEFT);
    }
}
