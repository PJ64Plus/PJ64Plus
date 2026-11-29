#include "stdafx.h"

#include "../ThemeColors.h"
#include "wtl-BitmapPicture.h"

#include <vector>

namespace
{
// The stock About-screen bitmap is black-on-white. Remap it to amber-on-dark
// once at load time so the themed dialogs never show a white logo panel.
HBITMAP CreateThemedBitmap(HBITMAP Source)
{
    BITMAP BitmapInfo;
    if (::GetObject(Source, sizeof(BitmapInfo), &BitmapInfo) == 0)
    {
        return nullptr;
    }

    BITMAPINFO Header;
    memset(&Header, 0, sizeof(Header));
    Header.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    Header.bmiHeader.biWidth = BitmapInfo.bmWidth;
    Header.bmiHeader.biHeight = BitmapInfo.bmHeight;
    Header.bmiHeader.biPlanes = 1;
    Header.bmiHeader.biBitCount = 24;
    Header.bmiHeader.biCompression = BI_RGB;

    const size_t Stride = (((size_t)BitmapInfo.bmWidth * 3 + 3) / 4) * 4;
    std::vector<BYTE> Pixels(Stride * (size_t)BitmapInfo.bmHeight, 0);

    HDC ScreenDC = ::GetDC(nullptr);
    if (ScreenDC == nullptr || ::GetDIBits(ScreenDC, Source, 0, BitmapInfo.bmHeight, &Pixels[0], &Header, DIB_RGB_COLORS) == 0)
    {
        if (ScreenDC != nullptr)
        {
            ::ReleaseDC(nullptr, ScreenDC);
        }
        return nullptr;
    }

    const int BackgroundR = GetRValue(Shell64Theme::Background);
    const int BackgroundG = GetGValue(Shell64Theme::Background);
    const int BackgroundB = GetBValue(Shell64Theme::Background);
    const int AccentR = GetRValue(Shell64Theme::Accent);
    const int AccentG = GetGValue(Shell64Theme::Accent);
    const int AccentB = GetBValue(Shell64Theme::Accent);

    for (int y = 0; y < BitmapInfo.bmHeight; y++)
    {
        BYTE * Row = &Pixels[y * Stride];
        for (int x = 0; x < BitmapInfo.bmWidth; x++)
        {
            BYTE * Pixel = Row + (size_t)x * 3;
            double Ink = (255.0 - (Pixel[0] + Pixel[1] + Pixel[2]) / 3.0) / 255.0;
            Pixel[0] = (BYTE)(BackgroundB + Ink * (AccentB - BackgroundB));
            Pixel[1] = (BYTE)(BackgroundG + Ink * (AccentG - BackgroundG));
            Pixel[2] = (BYTE)(BackgroundR + Ink * (AccentR - BackgroundR));
        }
    }

    HBITMAP Result = ::CreateCompatibleBitmap(ScreenDC, BitmapInfo.bmWidth, BitmapInfo.bmHeight);
    if (Result != nullptr)
    {
        ::SetDIBits(ScreenDC, Result, 0, BitmapInfo.bmHeight, &Pixels[0], &Header, DIB_RGB_COLORS);
    }
    ::ReleaseDC(nullptr, ScreenDC);
    return Result;
}
} // namespace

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

    HBITMAP Source = (HBITMAP)::LoadImage(ModuleHelper::GetResourceInstance(), lpszResourceName, IMAGE_BITMAP, 0, 0, LR_DEFAULTCOLOR);
    if (Source == nullptr)
    {
        return;
    }
    HBITMAP Themed = CreateThemedBitmap(Source);
    ::DeleteObject(Source);
    if (Themed != nullptr)
    {
        SetBitmap(Themed);
    }
}

void CBitmapPicture::SetBackroundBrush(HBRUSH brush)
{
    m_BackgroundBrush.Attach(brush);
}
