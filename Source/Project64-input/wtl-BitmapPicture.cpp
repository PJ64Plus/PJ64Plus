#include "wtl-BitmapPicture.h"
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")

namespace
{
HBITMAP LoadPngResource(HINSTANCE instance, int resourceId, const wchar_t * resourceName)
{
	HRSRC resource = ::FindResourceW(instance, resourceId > 0 ? MAKEINTRESOURCEW(resourceId) : resourceName, RT_RCDATA);
	if (resource == nullptr)
	{
		return nullptr;
	}

	const DWORD size = ::SizeofResource(instance, resource);
	HGLOBAL data = ::LoadResource(instance, resource);
	if (data == nullptr || size == 0)
	{
		return nullptr;
	}

	const void * bytes = ::LockResource(data);
	if (bytes == nullptr)
	{
		return nullptr;
	}

	HGLOBAL copy = ::GlobalAlloc(GMEM_MOVEABLE, size);
	if (copy == nullptr)
	{
		return nullptr;
	}
	void * destination = ::GlobalLock(copy);
	if (destination == nullptr)
	{
		::GlobalFree(copy);
		return nullptr;
	}
	memcpy(destination, bytes, size);
	::GlobalUnlock(copy);

	IStream * stream = nullptr;
	if (FAILED(::CreateStreamOnHGlobal(copy, FALSE, &stream)))
	{
		::GlobalFree(copy);
		return nullptr;
	}

	static bool started = false;
	if (!started)
	{
		Gdiplus::GdiplusStartupInput input;
		ULONG_PTR token = 0;
		if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok)
		{
			stream->Release();
			::GlobalFree(copy);
			return nullptr;
		}
		started = true;
	}

	HBITMAP bitmap = nullptr;
	Gdiplus::Bitmap * image = Gdiplus::Bitmap::FromStream(stream);
	if (image != nullptr)
	{
		if (image->GetLastStatus() == Gdiplus::Ok)
		{
			// The PNG has a transparent background; flatten it onto the PJ64Plus
			// dialog colour so the glow blends with the page instead of the
			// classic light button face.
			image->GetHBITMAP(Gdiplus::Color(255, 0x0B, 0x0F, 0x13), &bitmap);
		}
		delete image;
	}

	stream->Release();
	::GlobalFree(copy);
	return bitmap;
}
}

CBitmapPicture::CBitmapPicture() :
	m_hBitmap(nullptr),
	m_nResourceID(-1),
	m_ResourceIcon(false)
{
	memset(&m_bmInfo, 0, sizeof(m_bmInfo));
	m_BackgroundBrush.CreateSolidBrush(RGB(0x0B, 0x0F, 0x13));
}

LRESULT CBitmapPicture::OnPaint(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL &/*bHandled*/)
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
    else
    {
        // IDB_CONTROLLER is embedded as a PNG in RCDATA so it can keep its
        // transparent background. Decode it once and cache the composited
        // bitmap; fall back to a classic BITMAP resource if it is not there.
        if (m_hBitmap.IsNull() && m_nResourceID > 0)
        {
            HBITMAP loaded = LoadPngResource(ModuleHelper::GetResourceInstance(), m_nResourceID, m_strResourceName.c_str());
            if (loaded != nullptr)
            {
                m_hBitmap.Attach(loaded);
                ::GetObject(m_hBitmap, sizeof(BITMAP), &m_bmInfo);
            }
        }

        if (!m_hBitmap.IsNull())
        {
            CDC dcMem;
            dcMem.CreateCompatibleDC(dc);
            HBITMAP oldBitmap = dcMem.SelectBitmap(m_hBitmap);
            dc.SetStretchBltMode(HALFTONE);
            dc.StretchBlt(rect.left, rect.top, rect.Width(), rect.Height(), dcMem, 0, 0, m_bmInfo.bmWidth, m_bmInfo.bmHeight, SRCCOPY);
            dcMem.SelectBitmap(oldBitmap);
        }
        else
        {
            CBitmap hBmp = (HBITMAP)::LoadImage(ModuleHelper::GetResourceInstance(), m_nResourceID > 0 ? MAKEINTRESOURCE(m_nResourceID) : m_strResourceName.c_str(), IMAGE_BITMAP, 0, 0, LR_LOADMAP3DCOLORS);
            BITMAP bm;
            hBmp.GetBitmap(&bm);

            CDC dcMem;
            dcMem.CreateCompatibleDC(dc);
            dcMem.SelectBitmap(hBmp);
            dc.StretchBlt(rect.left, rect.top, rect.Width(), rect.Height(), dcMem, 0, 0, bm.bmWidth, bm.bmHeight, SRCCOPY);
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
		m_nResourceID = (((DWORD_PTR)lpszResourceName) & 0xFFFF);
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
        m_nResourceID = (((DWORD_PTR)lpszResourceName) & 0xFFFF);
    }
    else
    {
        m_strResourceName = lpszResourceName;
    }
    m_ResourceIcon = false;
}

void CBitmapPicture::SetBackroundBrush(HBRUSH brush)
{
	m_BackgroundBrush.Attach(brush);
}
