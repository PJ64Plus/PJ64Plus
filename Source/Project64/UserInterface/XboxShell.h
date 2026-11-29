#pragma once

#include <map>
#include <string>
#include <vector>
#include <windows.h>

#include "RomBrowser.h"

typedef DWORD(WINAPI * XBOXSHELL_XINPUTGETSTATE)(DWORD, void *);

class CXboxShell
{
public:
    CXboxShell(CRomBrowser & RomBrowser, HWND Parent);
    ~CXboxShell(void);

    bool Create(void);
    void Destroy(void);
    void Show(bool ShowWindow);
    bool IsVisible(void) const
    {
        return m_hWnd != nullptr && IsWindowVisible(m_hWnd) != FALSE;
    }
    void Refresh(void);
    void Resize(int Width, int Height);
    HWND Handle(void) const
    {
        return m_hWnd;
    }

private:
    struct SHELL_TILE
    {
        RECT Rect;
        int RomIndex;
        std::wstring Title;
        std::wstring Subtitle;
    };

    enum
    {
        Sidebar_Library = 0,
        Sidebar_Recent = 1,
        Sidebar_Count = 2
    };

    enum
    {
        ScrollHit_None = 0,
        ScrollHit_Thumb = 1,
        ScrollHit_Above = 2,
        ScrollHit_Below = 3
    };

    typedef std::map<std::string, HBITMAP> COVER_MAP;
    typedef std::map<std::string, std::string> COVER_INDEX;

    static LRESULT CALLBACK WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
    static bool RegisterShellClass(void);

    void OnPaint(HDC hdc);
    void OnKeyDown(WPARAM wParam);
    void OnMouseMove(int X, int Y);
    void OnMouseDown(int X, int Y, bool DoubleClick);
    void OnMouseUp(void);
    void OnMouseWheel(int Delta);
    void OnTimer(void);
    void OnSize(int Width, int Height);

    void BuildTiles(void);
    void DrawBackground(HDC hdc, const RECT & rc);
    void DrawTopBar(HDC hdc, const RECT & rc);
    void DrawSidebar(HDC hdc, const RECT & rc);
    void DrawTiles(HDC hdc, const RECT & rc);
    void DrawScrollBar(HDC hdc, const RECT & rc);

    int TileAt(int X, int Y) const;
    int SidebarAt(int X, int Y) const;
    int ScrollBarHitTest(int X, int Y, const RECT & Client) const;
    RECT ScrollBarTrack(const RECT & Client) const;
    RECT ScrollBarThumb(const RECT & Client) const;
    int SidebarWidth(void) const;
    int TopBarHeight(void) const;
    int TileColumns(void) const;
    void SelectTile(int Index);
    void LaunchSelected(void);
    void ScrollTo(int Offset);

    HBITMAP LoadCover(const CRomList::ROM_INFO * Info);
    void BuildCoverIndex(void);
    void ReleaseCovers(void);
    std::string CoversDirectory(void) const;

    CRomBrowser & m_RomBrowser;
    HWND m_Parent;
    HWND m_hWnd;
    bool m_RecentOnly;
    int m_SelectedTile;
    int m_HoverTile;
    int m_HoverSidebar;
    int m_ScrollY;
    int m_ContentHeight;
    int m_ClientWidth;
    int m_ClientHeight;
    bool m_DraggingThumb;
    int m_DragStartY;
    int m_DragStartScroll;
    std::vector<SHELL_TILE> m_Tiles;
    COVER_MAP m_Covers;
    COVER_INDEX m_CoverFiles;
    bool m_CoverIndexBuilt;
    HMODULE m_XInputModule;
    XBOXSHELL_XINPUTGETSTATE m_XInputGetState;
    WORD m_PrevButtons;
    UINT_PTR m_PollTimer;
    HFONT m_TitleFont;
    HFONT m_UiFont;
    HFONT m_SmallFont;
    HBRUSH m_BackgroundBrush;
    HBRUSH m_SurfaceBrush;
    HBRUSH m_WellBrush;
    HBRUSH m_AccentBrush;
    HBRUSH m_AccentTintBrush;
    HBRUSH m_BorderBrush;
    HBRUSH m_TextBrush;
    HBRUSH m_MutedTextBrush;
};
