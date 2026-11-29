#define NOMINMAX
#include "stdafx.h"

#include "../Settings/UISettings.h"
#include "Debugger/ScriptAPI/N64Image.h"
#include "MainWindow.h"
#include "RomBrowser.h"
#include "XboxShell.h"
#include <algorithm>
#include <fstream>

namespace
{
const wchar_t SHELL_CLASS_NAME[] = L"Project64XboxShell";

const DWORD XINPUT_GAMEPAD_DPAD_UP = 0x0001;
const DWORD XINPUT_GAMEPAD_DPAD_DOWN = 0x0002;
const DWORD XINPUT_GAMEPAD_DPAD_LEFT = 0x0004;
const DWORD XINPUT_GAMEPAD_DPAD_RIGHT = 0x0008;
const DWORD XINPUT_GAMEPAD_START = 0x0010;
const DWORD XINPUT_GAMEPAD_A = 0x0040;

struct XINPUT_STATE_LEAN
{
    DWORD dwPacketNumber;
    WORD wButtons;
    BYTE bLeftTrigger;
    BYTE bRightTrigger;
    SHORT sThumbLX;
    SHORT sThumbLY;
    SHORT sThumbRX;
    SHORT sThumbRY;
};

const UINT_PTR XINPUT_TIMER_ID = 1;

COLORREF ShellColor_Background(void)
{
    return RGB(0x11, 0x12, 0x14);
}
COLORREF ShellColor_Surface(void)
{
    return RGB(0x17, 0x19, 0x1D);
}
COLORREF ShellColor_Well(void)
{
    return RGB(0x13, 0x15, 0x18);
}
COLORREF ShellColor_Border(void)
{
    return RGB(0x26, 0x2A, 0x32);
}
COLORREF ShellColor_Accent(void)
{
    return RGB(0xD9, 0x77, 0x06);
}
COLORREF ShellColor_AccentTint(void)
{
    return RGB(0x23, 0x1B, 0x11);
}
COLORREF ShellColor_Text(void)
{
    return RGB(0xEC, 0xEE, 0xF2);
}
COLORREF ShellColor_Muted(void)
{
    return RGB(0x9B, 0xA3, 0xB0);
}

float ShellScale(void)
{
    float Scale = DPIScale();
    return Scale < 1.0f ? 1.0f : Scale;
}

int Scaled(float Value, float Scale)
{
    return (int)(Value * Scale + 0.5f);
}

template <typename T>
T ShellMin(T a, T b)
{
    return a < b ? a : b;
}

template <typename T>
T ShellMax(T a, T b)
{
    return a > b ? a : b;
}

std::wstring SanitizeId(const std::string & Value)
{
    std::wstring Result;
    for (size_t i = 0; i < Value.length(); i++)
    {
        unsigned char c = (unsigned char)Value[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_')
        {
            Result.push_back((wchar_t)c);
        }
        else
        {
            Result.push_back(L'_');
        }
    }
    return Result;
}
} // namespace

CXboxShell::CXboxShell(CRomBrowser & RomBrowser, HWND Parent) :
    m_RomBrowser(RomBrowser),
    m_Parent(Parent),
    m_hWnd(nullptr),
    m_RecentOnly(false),
    m_SelectedTile(0),
    m_HoverTile(-1),
    m_HoverSidebar(-1),
    m_ScrollY(0),
    m_ContentHeight(0),
    m_ClientWidth(0),
    m_ClientHeight(0),
    m_XInputModule(nullptr),
    m_XInputGetState(nullptr),
    m_PrevButtons(0),
    m_PollTimer(0),
    m_TitleFont(nullptr),
    m_UiFont(nullptr),
    m_SmallFont(nullptr),
    m_BackgroundBrush(CreateSolidBrush(ShellColor_Background())),
    m_SurfaceBrush(CreateSolidBrush(ShellColor_Surface())),
    m_WellBrush(CreateSolidBrush(ShellColor_Well())),
    m_AccentBrush(CreateSolidBrush(ShellColor_Accent())),
    m_AccentTintBrush(CreateSolidBrush(ShellColor_AccentTint())),
    m_BorderBrush(CreateSolidBrush(ShellColor_Border())),
    m_TextBrush(CreateSolidBrush(ShellColor_Text())),
    m_MutedTextBrush(CreateSolidBrush(ShellColor_Muted()))
{
    float Scale = ShellScale();

    m_TitleFont = CreateFontW(-Scaled(22, Scale), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    m_UiFont = CreateFontW(-Scaled(14, Scale), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                           CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    m_SmallFont = CreateFontW(-Scaled(11, Scale), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
}

CXboxShell::~CXboxShell(void)
{
    Destroy();
}

bool CXboxShell::RegisterShellClass(void)
{
    WNDCLASS wc;
    memset(&wc, 0, sizeof(wc));
    wc.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = SHELL_CLASS_NAME;

    if (RegisterClass(&wc) != 0)
    {
        return true;
    }
    return GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}

bool CXboxShell::Create(void)
{
    if (m_hWnd != nullptr)
    {
        return true;
    }
    if (!RegisterShellClass())
    {
        return false;
    }

    RECT rc;
    GetClientRect(m_Parent, &rc);
    m_ClientWidth = rc.right;
    m_ClientHeight = rc.bottom;

    m_hWnd = CreateWindowExW(0, SHELL_CLASS_NAME, L"Project64 Shell",
                             WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
                             0, 0, m_ClientWidth, m_ClientHeight,
                             m_Parent, nullptr, GetModuleHandle(nullptr), this);
    if (m_hWnd == nullptr)
    {
        return false;
    }

    SetWindowLongPtr(m_hWnd, GWLP_USERDATA, (LONG_PTR)this);
    ShowWindow(m_hWnd, SW_HIDE);

    m_XInputModule = LoadLibraryW(L"xinput1_3.dll");
    if (m_XInputModule == nullptr)
    {
        m_XInputModule = LoadLibraryW(L"xinput9_1_0.dll");
    }
    if (m_XInputModule != nullptr)
    {
        m_XInputGetState = (XBOXSHELL_XINPUTGETSTATE)GetProcAddress(m_XInputModule, "XInputGetState");
    }
    if (m_XInputGetState != nullptr)
    {
        m_PollTimer = SetTimer(m_hWnd, XINPUT_TIMER_ID, 120, nullptr);
    }
    return true;
}

void CXboxShell::Destroy(void)
{
    if (m_PollTimer != 0 && m_hWnd != nullptr)
    {
        KillTimer(m_hWnd, m_PollTimer);
        m_PollTimer = 0;
    }
    if (m_XInputModule != nullptr)
    {
        FreeLibrary(m_XInputModule);
        m_XInputModule = nullptr;
    }
    m_XInputGetState = nullptr;

    if (m_hWnd != nullptr)
    {
        DestroyWindow(m_hWnd);
        m_hWnd = nullptr;
    }
    ReleaseCovers();

    if (m_TitleFont)
    {
        DeleteObject(m_TitleFont);
        m_TitleFont = nullptr;
    }
    if (m_UiFont)
    {
        DeleteObject(m_UiFont);
        m_UiFont = nullptr;
    }
    if (m_SmallFont)
    {
        DeleteObject(m_SmallFont);
        m_SmallFont = nullptr;
    }
    if (m_BackgroundBrush)
    {
        DeleteObject(m_BackgroundBrush);
        m_BackgroundBrush = nullptr;
    }
    if (m_SurfaceBrush)
    {
        DeleteObject(m_SurfaceBrush);
        m_SurfaceBrush = nullptr;
    }
    if (m_WellBrush)
    {
        DeleteObject(m_WellBrush);
        m_WellBrush = nullptr;
    }
    if (m_AccentBrush)
    {
        DeleteObject(m_AccentBrush);
        m_AccentBrush = nullptr;
    }
    if (m_AccentTintBrush)
    {
        DeleteObject(m_AccentTintBrush);
        m_AccentTintBrush = nullptr;
    }
    if (m_BorderBrush)
    {
        DeleteObject(m_BorderBrush);
        m_BorderBrush = nullptr;
    }
    if (m_TextBrush)
    {
        DeleteObject(m_TextBrush);
        m_TextBrush = nullptr;
    }
    if (m_MutedTextBrush)
    {
        DeleteObject(m_MutedTextBrush);
        m_MutedTextBrush = nullptr;
    }
}

void CXboxShell::Show(bool ShowWindowFlag)
{
    if (m_hWnd == nullptr)
    {
        return;
    }

    if (ShowWindowFlag)
    {
        Refresh();
        ShowWindow(m_hWnd, SW_SHOW);
        SetWindowPos(m_hWnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
        SetFocus(m_hWnd);
    }
    else
    {
        ShowWindow(m_hWnd, SW_HIDE);
    }
    InvalidateRect(m_hWnd, nullptr, TRUE);
}

void CXboxShell::Refresh(void)
{
    BuildTiles();
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CXboxShell::Resize(int Width, int Height)
{
    m_ClientWidth = Width;
    m_ClientHeight = Height;
    if (m_hWnd != nullptr)
    {
        MoveWindow(m_hWnd, 0, 0, Width, Height, FALSE);
        OnSize(Width, Height);
    }
}

int CXboxShell::SidebarWidth(void) const
{
    return Scaled(220, ShellScale());
}

int CXboxShell::TopBarHeight(void) const
{
    return Scaled(88, ShellScale());
}

int CXboxShell::TileColumns(void) const
{
    float Scale = ShellScale();
    int TileWidth = Scaled(210, Scale);
    int Gap = Scaled(18, Scale);
    int Margin = Scaled(24, Scale);
    int Available = m_ClientWidth - SidebarWidth() - (Margin * 2);
    if (Available < TileWidth)
    {
        return 1;
    }
    return (Available + Gap) / (TileWidth + Gap);
}

void CXboxShell::OnSize(int Width, int Height)
{
    m_ClientWidth = Width;
    m_ClientHeight = Height;
    BuildTiles();
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CXboxShell::ScrollTo(int Offset)
{
    int Max = m_ContentHeight - m_ClientHeight;
    if (Max < 0)
    {
        Max = 0;
    }
    int NewOffset = ShellMax(0, ShellMin(Offset, Max));
    if (NewOffset == m_ScrollY)
    {
        return;
    }
    m_ScrollY = NewOffset;
    BuildTiles();
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CXboxShell::BuildTiles(void)
{
    m_Tiles.clear();

    float Scale = ShellScale();
    int Top = TopBarHeight();
    int Margin = Scaled(24, Scale);
    int TileWidth = Scaled(210, Scale);
    int TileHeight = Scaled(250, Scale);
    int Gap = Scaled(18, Scale);
    int Columns = TileColumns();

    std::vector<std::string> RecentFiles;
    if (m_RecentOnly)
    {
        size_t Count = UISettingsLoadDword(File_RecentGameFileCount);
        for (size_t i = 0; i < Count; i++)
        {
            stdstr Recent = UISettingsLoadStringIndex(File_RecentGameFileIndex, (int32_t)i);
            if (!Recent.empty())
            {
                RecentFiles.push_back(Recent);
            }
        }
    }

    size_t RomCount = m_RomBrowser.RomInfoCount();
    for (size_t i = 0; i < RomCount; i++)
    {
        const CRomList::ROM_INFO * Info = m_RomBrowser.RomInfo(i);
        if (Info == nullptr)
        {
            continue;
        }

        if (m_RecentOnly)
        {
            bool Found = false;
            for (size_t r = 0; r < RecentFiles.size(); r++)
            {
                if (_stricmp(RecentFiles[r].c_str(), Info->szFullFileName) == 0)
                {
                    Found = true;
                    break;
                }
            }
            if (!Found)
            {
                continue;
            }
        }

        SHELL_TILE Tile;
        memset(&Tile, 0, sizeof(Tile));
        int Column = (int)(m_Tiles.size() % (size_t)Columns);
        int Row = (int)(m_Tiles.size() / (size_t)Columns);
        Tile.Rect.left = SidebarWidth() + Margin + Column * (TileWidth + Gap);
        Tile.Rect.top = Top + Margin + Row * (TileHeight + Gap) - m_ScrollY;
        Tile.Rect.right = Tile.Rect.left + TileWidth;
        Tile.Rect.bottom = Tile.Rect.top + TileHeight;
        Tile.RomIndex = (int)i;

        const char * GoodName = Info->GoodName;
        if (GoodName == nullptr || GoodName[0] == 0 || strcmp(GoodName, "#340#") == 0)
        {
            GoodName = Info->FileName;
        }
        Tile.Title = stdstr(GoodName).ToUTF16();

        std::string Subtitle;
        if (Info->Status[0] != 0 && strcmp(Info->Status, "Unknown") != 0)
        {
            Subtitle = Info->Status;
        }
        if (Info->Genre[0] != 0)
        {
            if (!Subtitle.empty())
            {
                Subtitle += "  -  ";
            }
            Subtitle += Info->Genre;
        }
        if (Info->CartID[0] != 0)
        {
            if (!Subtitle.empty())
            {
                Subtitle += "  -  ";
            }
            Subtitle += Info->CartID;
        }
        Tile.Subtitle = stdstr(Subtitle.empty() ? "Nintendo 64" : Subtitle.c_str()).ToUTF16();
        m_Tiles.push_back(Tile);
    }

    int Rows = (int)((m_Tiles.size() + (size_t)(Columns - 1)) / (size_t)Columns);
    m_ContentHeight = Rows <= 0 ? m_ClientHeight : Top + Margin + Rows * (TileHeight + Gap) + Margin;
    if (m_ContentHeight < m_ClientHeight)
    {
        m_ContentHeight = m_ClientHeight;
    }
    if (m_SelectedTile >= (int)m_Tiles.size())
    {
        m_SelectedTile = m_Tiles.empty() ? 0 : (int)m_Tiles.size() - 1;
    }
    ScrollTo(m_ScrollY);
}

void CXboxShell::DrawBackground(HDC hdc, const RECT & rc)
{
    FillRect(hdc, &rc, m_BackgroundBrush);

    RECT Sidebar;
    Sidebar.left = 0;
    Sidebar.top = 0;
    Sidebar.right = SidebarWidth();
    Sidebar.bottom = rc.bottom;
    FillRect(hdc, &Sidebar, m_SurfaceBrush);

    RECT Top;
    Top.left = Sidebar.right;
    Top.top = 0;
    Top.right = rc.right;
    Top.bottom = TopBarHeight();
    FillRect(hdc, &Top, m_WellBrush);

    HPEN Pen = CreatePen(PS_SOLID, 1, ShellColor_Border());
    HGDIOBJ OldPen = SelectObject(hdc, Pen);
    MoveToEx(hdc, Sidebar.right - 1, 0, nullptr);
    LineTo(hdc, Sidebar.right - 1, rc.bottom);
    MoveToEx(hdc, Sidebar.right, Top.bottom - 1, nullptr);
    LineTo(hdc, rc.right, Top.bottom - 1);
    SelectObject(hdc, OldPen);
    DeleteObject(Pen);
}

void CXboxShell::DrawTopBar(HDC hdc, const RECT & rc)
{
    float Scale = ShellScale();
    int Left = SidebarWidth() + Scaled(24, Scale);

    SetTextColor(hdc, ShellColor_Text());
    SetBkMode(hdc, TRANSPARENT);
    HGDIOBJ OldFont = SelectObject(hdc, m_TitleFont);
    std::wstring Title = L"PROJECT64";
    TextOutW(hdc, Left, Scaled(14, Scale), Title.c_str(), (int)Title.length());

    SelectObject(hdc, m_SmallFont);
    SetTextColor(hdc, ShellColor_Accent());
    std::wstring Sub = L"XBOX SHELL";
    TextOutW(hdc, Left, Scaled(44, Scale), Sub.c_str(), (int)Sub.length());

    SetTextColor(hdc, ShellColor_Muted());
    std::wstring Count = stdstr_f("%d games", (int)m_Tiles.size()).ToUTF16();
    RECT CountRect;
    CountRect.left = SidebarWidth();
    CountRect.top = 0;
    CountRect.right = rc.right - Scaled(24, Scale);
    CountRect.bottom = TopBarHeight();
    DrawTextW(hdc, Count.c_str(), (int)Count.length(), &CountRect, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);

    SelectObject(hdc, OldFont);
}

void CXboxShell::DrawSidebar(HDC hdc, const RECT & rc)
{
    float Scale = ShellScale();
    const wchar_t * Items[Sidebar_Count] = {L"Library", L"Recent"};
    int ItemHeight = Scaled(52, Scale);
    int Top = TopBarHeight() + Scaled(24, Scale);
    int Left = Scaled(18, Scale);
    int Width = SidebarWidth() - (Left * 2);

    SetBkMode(hdc, TRANSPARENT);
    for (int i = 0; i < Sidebar_Count; i++)
    {
        RECT Item;
        Item.left = Left;
        Item.top = Top + i * ItemHeight;
        Item.right = Left + Width;
        Item.bottom = Item.top + ItemHeight - Scaled(6, Scale);

        bool Active = false;
        if (i == Sidebar_Library)
        {
            Active = !m_RecentOnly;
        }
        if (i == Sidebar_Recent)
        {
            Active = m_RecentOnly;
        }

        if (Active)
        {
            FillRect(hdc, &Item, Active ? m_AccentTintBrush : m_WellBrush);
            RECT Bar = Item;
            Bar.right = Bar.left + Scaled(4, Scale);
            FillRect(hdc, &Bar, m_AccentBrush);
        }

        HGDIOBJ OldFont = SelectObject(hdc, m_UiFont);
        SetTextColor(hdc, Active || m_HoverSidebar == i ? ShellColor_Text() : ShellColor_Muted());
        RECT Text = Item;
        Text.left += Scaled(16, Scale);
        DrawTextW(hdc, Items[i], (int)wcslen(Items[i]), &Text, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
        SelectObject(hdc, OldFont);
    }

    HGDIOBJ OldFont = SelectObject(hdc, m_SmallFont);
    SetTextColor(hdc, ShellColor_Muted());
    std::wstring Hint = L"Arrows: move   Enter / A: launch";
    RECT HintRect;
    HintRect.left = Left;
    HintRect.top = rc.bottom - Scaled(54, Scale);
    HintRect.right = SidebarWidth() - Left;
    HintRect.bottom = rc.bottom - Scaled(10, Scale);
    DrawTextW(hdc, Hint.c_str(), (int)Hint.length(), &HintRect, DT_LEFT | DT_WORDBREAK);
    SelectObject(hdc, OldFont);
}

void CXboxShell::DrawTiles(HDC hdc, const RECT & rc)
{
    float Scale = ShellScale();
    int ClipTop = TopBarHeight();
    int ClipLeft = SidebarWidth();

    SaveDC(hdc);
    IntersectClipRect(hdc, ClipLeft, ClipTop, rc.right - Scaled(12, Scale), rc.bottom);

    for (size_t i = 0; i < m_Tiles.size(); i++)
    {
        const SHELL_TILE & Tile = m_Tiles[i];
        if (Tile.Rect.bottom < ClipTop || Tile.Rect.top > rc.bottom)
        {
            continue;
        }

        bool Focused = ((int)i == m_SelectedTile);
        bool Hovered = ((int)i == m_HoverTile);

        FillRect(hdc, &Tile.Rect, m_SurfaceBrush);
        if (Focused || Hovered)
        {
            FillRect(hdc, &Tile.Rect, m_AccentTintBrush);
        }

        RECT Border = Tile.Rect;
        FrameRect(hdc, &Border, Focused ? m_AccentBrush : m_BorderBrush);
        if (Focused)
        {
            InflateRect(&Border, -1, -1);
            FrameRect(hdc, &Border, m_AccentBrush);
        }

        int CoverHeight = Scaled(158, Scale);
        RECT Cover = Tile.Rect;
        Cover.left += Scaled(8, Scale);
        Cover.right -= Scaled(8, Scale);
        Cover.top += Scaled(8, Scale);
        Cover.bottom = Cover.top + CoverHeight;

        const CRomList::ROM_INFO * Info = m_RomBrowser.RomInfo(Tile.RomIndex);
        HBITMAP CoverBitmap = Info == nullptr ? nullptr : LoadCover(Info->szFullFileName, Info->CartID);
        if (CoverBitmap != nullptr)
        {
            HDC MemDC = CreateCompatibleDC(hdc);
            HGDIOBJ OldBitmap = SelectObject(MemDC, CoverBitmap);
            BITMAP bm;
            GetObject(CoverBitmap, sizeof(bm), &bm);
            StretchBlt(hdc, Cover.left, Cover.top, Cover.right - Cover.left, Cover.bottom - Cover.top,
                       MemDC, 0, 0, bm.bmWidth, bm.bmHeight, SRCCOPY);
            SelectObject(MemDC, OldBitmap);
            DeleteDC(MemDC);
        }
        else
        {
            FillRect(hdc, &Cover, m_WellBrush);
            std::wstring Letter = Tile.Title.substr(0, 1);
            HGDIOBJ OldFont = SelectObject(hdc, m_TitleFont);
            SetTextColor(hdc, ShellColor_Muted());
            DrawTextW(hdc, Letter.c_str(), (int)Letter.length(), &Cover, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
            SelectObject(hdc, OldFont);
        }

        RECT TitleRect = Tile.Rect;
        TitleRect.left += Scaled(12, Scale);
        TitleRect.right -= Scaled(12, Scale);
        TitleRect.top = Cover.bottom + Scaled(10, Scale);
        TitleRect.bottom = TitleRect.top + Scaled(42, Scale);

        HGDIOBJ OldFont = SelectObject(hdc, m_UiFont);
        SetTextColor(hdc, ShellColor_Text());
        DrawTextW(hdc, Tile.Title.c_str(), (int)Tile.Title.length(), &TitleRect,
                  DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);

        RECT SubRect = TitleRect;
        SubRect.top = TitleRect.bottom + Scaled(2, Scale);
        SubRect.bottom = Tile.Rect.bottom - Scaled(8, Scale);
        SelectObject(hdc, m_SmallFont);
        SetTextColor(hdc, ShellColor_Muted());
        DrawTextW(hdc, Tile.Subtitle.c_str(), (int)Tile.Subtitle.length(), &SubRect,
                  DT_LEFT | DT_SINGLELINE | DT_NOPREFIX | DT_WORD_ELLIPSIS);
        SelectObject(hdc, OldFont);
    }

    RestoreDC(hdc, -1);
    DrawScrollBar(hdc, rc);
}

void CXboxShell::DrawScrollBar(HDC hdc, const RECT & rc)
{
    int Max = m_ContentHeight - m_ClientHeight;
    if (Max <= 0)
    {
        return;
    }

    float Scale = ShellScale();
    int Width = Scaled(8, Scale);
    int TrackTop = TopBarHeight() + Scaled(8, Scale);
    int TrackBottom = rc.bottom - Scaled(8, Scale);
    int TrackHeight = TrackBottom - TrackTop;
    int ThumbHeight = ShellMax(Scaled(40, Scale), TrackHeight * m_ClientHeight / m_ContentHeight);
    int Pos = TrackTop + (TrackHeight - ThumbHeight) * m_ScrollY / Max;

    RECT Track;
    Track.left = rc.right - Width - Scaled(4, Scale);
    Track.top = TrackTop;
    Track.right = Track.left + Width;
    Track.bottom = TrackBottom;
    FillRect(hdc, &Track, m_WellBrush);

    RECT Thumb = Track;
    Thumb.top = Pos;
    Thumb.bottom = Pos + ThumbHeight;
    FillRect(hdc, &Thumb, m_AccentBrush);
}

void CXboxShell::OnPaint(HDC hdc)
{
    RECT rc;
    GetClientRect(m_hWnd, &rc);
    if (rc.right <= 0 || rc.bottom <= 0)
    {
        return;
    }

    HDC MemDC = CreateCompatibleDC(hdc);
    HBITMAP MemBitmap = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    HGDIOBJ OldBitmap = SelectObject(MemDC, MemBitmap);

    DrawBackground(MemDC, rc);
    DrawTopBar(MemDC, rc);
    DrawSidebar(MemDC, rc);
    DrawTiles(MemDC, rc);

    BitBlt(hdc, 0, 0, rc.right, rc.bottom, MemDC, 0, 0, SRCCOPY);

    SelectObject(MemDC, OldBitmap);
    DeleteObject(MemBitmap);
    DeleteDC(MemDC);
}

int CXboxShell::TileAt(int X, int Y) const
{
    for (size_t i = 0; i < m_Tiles.size(); i++)
    {
        if (PtInRect(&m_Tiles[i].Rect, POINT{X, Y}))
        {
            return (int)i;
        }
    }
    return -1;
}

int CXboxShell::SidebarAt(int X, int Y) const
{
    if (X < 0 || X > SidebarWidth())
    {
        return -1;
    }
    float Scale = ShellScale();
    int ItemHeight = Scaled(52, Scale);
    int Top = TopBarHeight() + Scaled(24, Scale);
    if (Y < Top || Y > Top + Sidebar_Count * ItemHeight)
    {
        return -1;
    }
    int Index = (Y - Top) / ItemHeight;
    return Index >= 0 && Index < Sidebar_Count ? Index : -1;
}

void CXboxShell::SelectTile(int Index)
{
    if (Index < 0 || Index >= (int)m_Tiles.size())
    {
        return;
    }

    int OldSelected = m_SelectedTile;
    m_SelectedTile = Index;

    float Scale = ShellScale();
    int Top = TopBarHeight() + Scaled(24, Scale);
    int Bottom = m_ClientHeight - Scaled(24, Scale);
    const RECT & Rect = m_Tiles[m_SelectedTile].Rect;
    if (Rect.top < Top)
    {
        ScrollTo(m_ScrollY + Rect.top - Top);
    }
    else if (Rect.bottom > Bottom)
    {
        ScrollTo(m_ScrollY + Rect.bottom - Bottom);
    }

    if (OldSelected != m_SelectedTile && m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CXboxShell::LaunchSelected(void)
{
    if (m_SelectedTile < 0 || m_SelectedTile >= (int)m_Tiles.size())
    {
        return;
    }
    m_RomBrowser.LaunchRom(m_Tiles[m_SelectedTile].RomIndex);
}

void CXboxShell::OnKeyDown(WPARAM wParam)
{
    if (m_Tiles.empty())
    {
        return;
    }

    int Columns = TileColumns();
    switch (wParam)
    {
    case VK_LEFT:
        SelectTile(ShellMax(0, m_SelectedTile - 1));
        break;
    case VK_RIGHT:
        SelectTile(ShellMin((int)m_Tiles.size() - 1, m_SelectedTile + 1));
        break;
    case VK_UP:
        SelectTile(ShellMax(0, m_SelectedTile - Columns));
        break;
    case VK_DOWN:
        SelectTile(ShellMin((int)m_Tiles.size() - 1, m_SelectedTile + Columns));
        break;
    case VK_HOME:
        SelectTile(0);
        break;
    case VK_END:
        SelectTile((int)m_Tiles.size() - 1);
        break;
    case VK_PRIOR:
        ScrollTo(m_ScrollY - m_ClientHeight / 2);
        break;
    case VK_NEXT:
        ScrollTo(m_ScrollY + m_ClientHeight / 2);
        break;
    case VK_RETURN:
        LaunchSelected();
        break;
    default:
        break;
    }
}

void CXboxShell::OnMouseMove(int X, int Y)
{
    int Tile = TileAt(X, Y);
    int SidebarItem = Tile < 0 ? SidebarAt(X, Y) : -1;
    if (Tile != m_HoverTile || SidebarItem != m_HoverSidebar)
    {
        m_HoverTile = Tile;
        m_HoverSidebar = SidebarItem;
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CXboxShell::OnMouseDown(int X, int Y, bool DoubleClick)
{
    int SidebarItem = SidebarAt(X, Y);
    if (SidebarItem >= 0)
    {
        m_RecentOnly = SidebarItem == Sidebar_Recent;
        m_SelectedTile = 0;
        m_ScrollY = 0;
        BuildTiles();
        SetFocus(m_hWnd);
        return;
    }

    int Tile = TileAt(X, Y);
    if (Tile >= 0)
    {
        SelectTile(Tile);
        SetFocus(m_hWnd);
        if (DoubleClick)
        {
            LaunchSelected();
        }
    }
}

void CXboxShell::OnMouseWheel(int Delta)
{
    int Step = Scaled(90, ShellScale());
    ScrollTo(m_ScrollY - (Delta / 120) * Step);
}

void CXboxShell::OnTimer(void)
{
    if (m_XInputGetState == nullptr || !IsWindowVisible(m_hWnd))
    {
        return;
    }

    XINPUT_STATE_LEAN State;
    memset(&State, 0, sizeof(State));
    if (m_XInputGetState(0, &State) != 0)
    {
        m_PrevButtons = 0;
        return;
    }

    WORD Pressed = (WORD)(State.wButtons & ~m_PrevButtons);
    m_PrevButtons = State.wButtons;

    if (Pressed & XINPUT_GAMEPAD_DPAD_LEFT)
    {
        OnKeyDown(VK_LEFT);
    }
    if (Pressed & XINPUT_GAMEPAD_DPAD_RIGHT)
    {
        OnKeyDown(VK_RIGHT);
    }
    if (Pressed & XINPUT_GAMEPAD_DPAD_UP)
    {
        OnKeyDown(VK_UP);
    }
    if (Pressed & XINPUT_GAMEPAD_DPAD_DOWN)
    {
        OnKeyDown(VK_DOWN);
    }
    if (Pressed & (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_START))
    {
        LaunchSelected();
    }
}

HBITMAP CXboxShell::LoadCover(const char * FullFileName, const char * CartID)
{
    if (FullFileName == nullptr)
    {
        return nullptr;
    }

    std::string Base = FullFileName;
    size_t Slash = Base.find_last_of("\\/");
    if (Slash != std::string::npos)
    {
        Base = Base.substr(Slash + 1);
    }
    size_t Dot = Base.find_last_of('.');
    if (Dot != std::string::npos)
    {
        Base = Base.substr(0, Dot);
    }

    std::string Id = (CartID != nullptr && CartID[0] != 0) ? CartID : Base;
    std::string Key = Id.empty() ? Base : Id;
    COVER_MAP::iterator Cached = m_Covers.find(Key);
    if (Cached != m_Covers.end())
    {
        return Cached->second;
    }

    CPath CoversPath(g_Settings->LoadStringVal(SupportFile_SettingsDirectory).c_str());
    CoversPath.AppendDirectory("Covers");
    std::string CoversDir = CoversPath;
    if (!CoversDir.empty() && CoversDir[CoversDir.length() - 1] != '\\')
    {
        CoversDir += '\\';
    }

    std::vector<std::string> Candidates;
    Candidates.push_back(CoversDir + stdstr_f("%s.png", Key.c_str()));
    if (!Base.empty() && _stricmp(Base.c_str(), Key.c_str()) != 0)
    {
        Candidates.push_back(CoversDir + stdstr_f("%s.png", Base.c_str()));
    }

    std::vector<uint8_t> FileData;
    for (size_t i = 0; i < Candidates.size(); i++)
    {
        std::ifstream File(Candidates[i].c_str(), std::ios::binary | std::ios::ate);
        if (!File.good())
        {
            continue;
        }
        std::streamsize Size = File.tellg();
        if (Size <= 8)
        {
            continue;
        }
        File.seekg(0, std::ios::beg);
        FileData.resize((size_t)Size);
        File.read((char *)&FileData[0], Size);
        break;
    }

    if (FileData.empty())
    {
        m_Covers.insert(COVER_MAP::value_type(Key, nullptr));
        return nullptr;
    }

    size_t Width = 0, Height = 0;
    std::vector<uint8_t> Rgba;
    if (CN64Image::ReadPNG(&FileData[0], FileData.size(), &Width, &Height, Rgba) != N64IMG_OK ||
        Width == 0 || Height == 0 || Rgba.size() < Width * Height * 4)
    {
        m_Covers.insert(COVER_MAP::value_type(Key, nullptr));
        return nullptr;
    }

    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = (LONG)Width;
    bi.bmiHeader.biHeight = -(LONG)Height;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    HDC ScreenDC = GetDC(nullptr);
    void * Bits = nullptr;
    HBITMAP Bitmap = CreateDIBSection(ScreenDC, &bi, DIB_RGB_COLORS, &Bits, nullptr, 0);
    ReleaseDC(nullptr, ScreenDC);
    if (Bitmap == nullptr || Bits == nullptr)
    {
        m_Covers.insert(COVER_MAP::value_type(Key, nullptr));
        return nullptr;
    }

    uint8_t * Dst = (uint8_t *)Bits;
    for (size_t i = 0; i < Width * Height; i++)
    {
        const uint8_t * Src = &Rgba[i * 4];
        Dst[i * 4 + 0] = Src[2];
        Dst[i * 4 + 1] = Src[1];
        Dst[i * 4 + 2] = Src[0];
        Dst[i * 4 + 3] = 255;
    }

    m_Covers.insert(COVER_MAP::value_type(Key, Bitmap));
    return Bitmap;
}

void CXboxShell::ReleaseCovers(void)
{
    for (COVER_MAP::iterator itr = m_Covers.begin(); itr != m_Covers.end(); itr++)
    {
        if (itr->second != nullptr)
        {
            DeleteObject(itr->second);
        }
    }
    m_Covers.clear();
}

LRESULT CALLBACK CXboxShell::WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CXboxShell * Shell = (CXboxShell *)GetWindowLongPtr(hWnd, GWLP_USERDATA);

    switch (uMsg)
    {
    case WM_CREATE:
    {
        LPCREATESTRUCT CreateStruct = (LPCREATESTRUCT)lParam;
        Shell = (CXboxShell *)CreateStruct->lpCreateParams;
        SetWindowLongPtr(hWnd, GWLP_USERDATA, (LONG_PTR)Shell);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
    {
        if (Shell != nullptr)
        {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            Shell->OnPaint(hdc);
            EndPaint(hWnd, &ps);
        }
        return 0;
    }
    case WM_SIZE:
        if (Shell != nullptr)
        {
            Shell->OnSize(LOWORD(lParam), HIWORD(lParam));
        }
        return 0;
    case WM_SETFOCUS:
        InvalidateRect(hWnd, nullptr, TRUE);
        return 0;
    case WM_KEYDOWN:
        if (Shell != nullptr)
        {
            Shell->OnKeyDown(wParam);
        }
        return 0;
    case WM_MOUSEMOVE:
        if (Shell != nullptr)
        {
            Shell->OnMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        }
        return 0;
    case WM_LBUTTONDOWN:
        if (Shell != nullptr)
        {
            Shell->OnMouseDown(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), false);
        }
        return 0;
    case WM_LBUTTONDBLCLK:
        if (Shell != nullptr)
        {
            Shell->OnMouseDown(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), true);
        }
        return 0;
    case WM_MOUSEWHEEL:
        if (Shell != nullptr)
        {
            Shell->OnMouseWheel(GET_WHEEL_DELTA_WPARAM(wParam));
        }
        return 0;
    case WM_TIMER:
        if (Shell != nullptr && wParam == XINPUT_TIMER_ID)
        {
            Shell->OnTimer();
        }
        return 0;
    case WM_DESTROY:
        if (Shell != nullptr)
        {
            Shell->ReleaseCovers();
        }
        SetWindowLongPtr(hWnd, GWLP_USERDATA, 0);
        return 0;
    default:
        break;
    }

    return DefWindowProc(hWnd, uMsg, wParam, lParam);
}
