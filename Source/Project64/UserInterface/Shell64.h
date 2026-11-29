#pragma once

#include <map>
#include <string>
#include <vector>
#include <windows.h>

#include "RomBrowser.h"

typedef DWORD(WINAPI * SHELL64_XINPUTGETSTATE)(DWORD, void *);

class CShell64
{
public:
    CShell64(CRomBrowser & RomBrowser, HWND Parent);
    ~CShell64(void);

    bool Create(void);
    void Destroy(void);
    void Show(bool ShowWindow);
    bool IsVisible(void) const
    {
        return m_hWnd != nullptr && IsWindowVisible(m_hWnd) != FALSE;
    }
    bool IsTextInputActive(void) const
    {
        return m_SearchFocused;
    }
    void Refresh(void);
    void Resize(int Width, int Height);
    std::string SelectedRomPath(void) const;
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

    struct SHELL_ROW
    {
        RECT Rect;
        int RomIndex;
        std::wstring Title;
        std::wstring CartID;
        std::wstring Status;
        std::wstring Genre;
        std::wstring Players;
        std::wstring FileName;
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

    enum
    {
        ShellView_Table = 0,
        ShellView_Grid = 1,
        ShellView_Count = 2
    };

    enum SHELL_HIT
    {
        Hit_None = 0,
        Hit_Search,
        Hit_SearchClear,
        Hit_ViewTable,
        Hit_ViewGrid,
        Hit_ScrollThumb,
        Hit_ScrollAbove,
        Hit_ScrollBelow,
        Hit_Sidebar,
        Hit_Item
    };

    typedef std::map<std::string, HBITMAP> COVER_MAP;
    typedef std::map<std::string, std::string> COVER_INDEX;

    static LRESULT CALLBACK WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
    static bool RegisterShellClass(void);

    void OnPaint(HDC hdc);
    void OnKeyDown(WPARAM wParam);
    void OnChar(WPARAM wParam);
    void OnMouseMove(int X, int Y);
    void OnMouseDown(int X, int Y, bool DoubleClick);
    void OnRightClick(int X, int Y);
    void OnMouseUp(void);
    void OnMouseWheel(int Delta);
    void OnTimer(void);
    void OnSize(int Width, int Height);

    void BuildVisibleRoms(void);
    void BuildView(void);
    void BuildTiles(void);
    void BuildRows(void);

    void DrawBackground(HDC hdc, const RECT & rc);
    void DrawTopBar(HDC hdc, const RECT & rc);
    void DrawSidebar(HDC hdc, const RECT & rc);
    void DrawContent(HDC hdc, const RECT & rc);
    void DrawTiles(HDC hdc, const RECT & rc);
    void DrawTable(HDC hdc, const RECT & rc);
    void DrawSearchBox(HDC hdc, const RECT & rc);
    void DrawViewButtons(HDC hdc);
    void DrawScrollBar(HDC hdc, const RECT & rc);

    SHELL_HIT HitTest(int X, int Y, const RECT & Client) const;
    int TileAt(int X, int Y) const;
    int RowAt(int X, int Y) const;
    int SidebarAt(int X, int Y) const;
    int ScrollBarHitTest(int X, int Y, const RECT & Client) const;
    RECT ScrollBarTrack(const RECT & Client) const;
    RECT ScrollBarThumb(const RECT & Client) const;
    RECT ContentRect(const RECT & Client) const;
    int SidebarWidth(void) const;
    int TopBarHeight(void) const;
    int TileColumns(void) const;
    int TableRowHeight(void) const;
    int TableHeaderHeight(void) const;

    void SelectCursor(int Index);
    void MoveCursor(int Delta);
    void SetViewMode(int View);
    void SetSearchFocus(bool Focus);
    void ClearSearch(void);
    void LaunchSelected(void);
    void ScrollTo(int Offset);

    bool MatchesSearch(const CRomList::ROM_INFO * Info) const;
    std::wstring DisplayTitle(const CRomList::ROM_INFO * Info) const;
    std::wstring MetaLine(const CRomList::ROM_INFO * Info) const;

    void UpdateTopBarRects(const RECT & Client);

    HBITMAP LoadCover(const CRomList::ROM_INFO * Info);
    void BuildCoverIndex(void);
    void ReleaseCovers(void);
    std::string CoversDirectory(void) const;

    CRomBrowser & m_RomBrowser;
    HWND m_Parent;
    HWND m_hWnd;
    bool m_RecentOnly;
    int m_ViewMode;
    int m_Cursor;
    int m_SelectedRom;
    int m_HoverTile;
    int m_HoverSidebar;
    int m_HoverHit;
    int m_ScrollY;
    int m_ContentHeight;
    int m_ClientWidth;
    int m_ClientHeight;
    bool m_DraggingThumb;
    int m_DragStartY;
    int m_DragStartScroll;
    std::vector<int> m_VisibleRoms;
    std::vector<SHELL_TILE> m_Tiles;
    std::vector<SHELL_ROW> m_Rows;
    std::wstring m_SearchText;
    size_t m_Caret;
    bool m_SearchFocused;
    RECT m_SearchRect;
    RECT m_SearchClearRect;
    RECT m_ViewTableRect;
    RECT m_ViewGridRect;
    COVER_MAP m_Covers;
    COVER_INDEX m_CoverFiles;
    bool m_CoverIndexBuilt;
    HMODULE m_XInputModule;
    SHELL64_XINPUTGETSTATE m_XInputGetState;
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
