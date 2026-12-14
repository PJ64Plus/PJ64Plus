#include "stdafx.h"

#include "../ThemeColors.h"
#include "wtl-BitmapPicture.h"
#include <gdiplus.h>

#pragma comment(lib, "gdiplus.lib")

namespace
{
static bool EnsureGdiplus(void)
{
    static ULONG_PTR Token = 0;
    static bool Failed = false;
    if (Token != 0)
    {
        return true;
    }
    if (Failed)
    {
        return false;
    }

    Gdiplus::GdiplusStartupInput Input;
    if (Gdiplus::GdiplusStartup(&Token, &Input, nullptr) != Gdiplus::Ok)
    {
        Failed = true;
        Token = 0;
        return false;
    }
    return true;
}

// Draw the bitmap scaled to the control with a proper resampling filter.
// StretchBlt defaults to COLORONCOLOR (nearest neighbour), which drops
// pixels and produces harsh aliasing when the image is shrunk. The image
// is also fitted into the control without distorting its aspect ratio.
static bool DrawBitmapHighQuality(HDC hDC, const CRect & Rect, HBITMAP hBitmap)
{
    if (!EnsureGdiplus())
    {
        return false;
    }

    Gdiplus::Bitmap Bitmap(hBitmap, nullptr);
    if (Bitmap.GetLastStatus() != Gdiplus::Ok)
    {
        return false;
    }

    const int SrcW = (int)Bitmap.GetWidth();
    const int SrcH = (int)Bitmap.GetHeight();
    int DestW = Rect.Width();
    int DestH = Rect.Height();
    if (SrcW <= 0 || SrcH <= 0 || DestW <= 0 || DestH <= 0)
    {
        return true;
    }

    if ((LONGLONG)DestW * SrcH > (LONGLONG)DestH * SrcW)
    {
        DestW = (int)(((LONGLONG)DestH * SrcW + SrcH / 2) / SrcH);
    }
    else
    {
        DestH = (int)(((LONGLONG)DestW * SrcH + SrcW / 2) / SrcW);
    }
    const int DestX = Rect.left + (Rect.Width() - DestW) / 2;
    const int DestY = Rect.top + (Rect.Height() - DestH) / 2;

    Gdiplus::Graphics Graphics(hDC);
    if (Graphics.GetLastStatus() != Gdiplus::Ok)
    {
        return false;
    }

    Graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    Graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    Graphics.SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);
    Graphics.DrawImage(&Bitmap, Gdiplus::Rect(DestX, DestY, DestW, DestH));
    return true;
}
} // namespace

CBitmapPicture::CBitmapPicture() :
    m_hBitmap(nullptr),
    m_nResourceID(-1),
    m_ResourceIcon(false)
{
    memset(&m_bmInfo, 0, sizeof(m_bmInfo));
    m_BackgroundBrush.CreateSolidBrush(PJ64PlusTheme::Background);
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
        if (!DrawBitmapHighQuality(dc, rect, m_hBitmap))
        {
            CDC dcMem;
            dcMem.CreateCompatibleDC(dc);
            dcMem.SelectBitmap(m_hBitmap);
            ::SetStretchBltMode(dc, HALFTONE);
            ::SetBrushOrgEx(dc, 0, 0, nullptr);
            dc.StretchBlt(rect.left, rect.top, rect.Width(), rect.Height(), dcMem, 0, 0, m_bmInfo.bmWidth, m_bmInfo.bmHeight, SRCCOPY);
        }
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
