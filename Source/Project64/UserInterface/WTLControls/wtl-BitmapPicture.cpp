#include "stdafx.h"

#include "../ThemeColors.h"
#include "wtl-BitmapPicture.h"

CBitmapPicture::CBitmapPicture() :
    m_hBitmap(nullptr),
    m_nResourceID(-1),
    m_ResourceIcon(false)
{
    memset(&m_bmInfo, 0, sizeof(m_bmInfo));
    m_BackgroundBrush.CreateSolidBrush(Shell64Theme::Background);
}

LRESULT CBitmapPicture::OnPaint(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL & /*bHandled*/)
{
    CPaintDC dc(m_hWnd);
    CRect rect;
    GetClientRect(&rect);

    CBrush PaintBrush;
    HBRUSH OldBrush = dc.SelectBrush(m_BackgroundBrush);
    dc.PatBlt(rect.left, rect.top, rect.Width(), rect.Height(), PATCOPY);
    if (m_ResourceIcon)
    {
        CIcon hIcon = (HICON)::LoadImage(ModuleHelper::GetResourceInstance(), m_nResourceID > 0 ? MAKEINTRESOURCE(m_nResourceID) : m_strResourceName.c_str(), IMAGE_ICON, m_IconWidth, m_IconHeight, LR_DEFAULTCOLOR | LR_DEFAULTSIZE);
        if (!hIcon.IsNull())
        {
            dc.DrawIconEx(0, 0, hIcon, rect.Width(), rect.Height(), 0, nullptr, DI_NORMAL);
        }
    }
    else if (!m_hBitmap.IsNull())
    {
        CDC dcMem;
        dcMem.CreateCompatibleDC(dc);
        dcMem.SelectBitmap(m_hBitmap);
        dc.StretchBlt(rect.left, rect.top, rect.Width(), rect.Height(), dcMem, 0, 0, m_bmInfo.bmWidth, m_bmInfo.bmHeight, SRCCOPY);
    }
    dc.SelectBrush(OldBrush);
    return 0;
}

bool CBitmapPicture::SetIcon(LPCWSTR lpszResourceName, uint32_t nWidth, uint32_t nHeight)
{
    CIcon hIcon = (HICON)::LoadImage(ModuleHelper::GetResourceInstance(), lpszResourceName, IMAGE_ICON, nWidth, nHeight, LR_DEFAULTCOLOR | LR_DEFAULTSIZE);
    if (hIcon.IsNull())
    {
        return false;
    }
    ICONINFO IconInfo;
    if (!hIcon.GetIconInfo(&IconInfo))
    {
        return false;
    }
    if (IS_INTRESOURCE(lpszResourceName))
    {
        m_nResourceID = (int)((LONG_PTR)lpszResourceName);
    }
    else
    {
        m_strResourceName = lpszResourceName;
    }
    m_ResourceIcon = true;
    m_IconWidth = nWidth;
    m_IconHeight = nHeight;
    return true;
}

bool CBitmapPicture::SetBitmap(HBITMAP hBitmap)
{
    m_hBitmap.Attach(hBitmap);
    return ::GetObject(m_hBitmap, sizeof(BITMAP), &m_bmInfo) != 0;
}

void CBitmapPicture::SetBitmap(LPCWSTR lpszResourceName)
{
    if (IS_INTRESOURCE(lpszResourceName))
    {
        m_nResourceID = (int)((LONG_PTR)lpszResourceName);
    }
    else
    {
        m_strResourceName = lpszResourceName;
    }
    m_ResourceIcon = false;

    // The About and Welcome screens use a pre-themed bitmap; keep its colours
    // intact instead of remapping it onto the shell accent palette.
    HBITMAP Source = (HBITMAP)::LoadImage(ModuleHelper::GetResourceInstance(), lpszResourceName, IMAGE_BITMAP, 0, 0, LR_DEFAULTCOLOR);
    if (Source == nullptr)
    {
        return;
    }
    SetBitmap(Source);
}

void CBitmapPicture::SetBackroundBrush(HBRUSH brush)
{
    m_BackgroundBrush.Attach(brush);
}
