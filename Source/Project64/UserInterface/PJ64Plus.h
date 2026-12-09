#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include <windows.h>

#include "RomBrowser.h"

typedef DWORD(WINAPI * PJ64PLUS_XINPUTGETSTATE)(DWORD, void *);

class CPJ64Plus
{
public:
    CPJ64Plus(CRomBrowser & RomBrowser, HWND Parent);
    ~CPJ64Plus(void);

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
    void RebuildCoverCache(void);
    void Resize(int Width, int Height, int Top = 0);
    std::string SelectedRomPath(void) const;
    HWND Handle(void) const
    {
        return m_hWnd;
    }

private:
    struct SHELL_TILE
    {
        RECT Rect;
        RECT PlayTimeIconRect;
        RECT StatusIconRect;
        RECT FileIconRect;
        RECT FavoriteIconRect;
        int RomIndex;
        std::wstring Title;
        std::wstring Subtitle;
    };

    struct SHELL_ROW
    {
        RECT Rect;
        RECT PlayTimeRect;
        RECT StatusIconRect;
        RECT FileIconRect;
        RECT FavoriteIconRect;
        int RomIndex;
        std::wstring Title;
        std::wstring CartID;
        std::wstring Region;
        std::wstring RegionCode;
        std::wstring Version;
        std::wstring Status;
        std::wstring Genre;
        std::wstring Players;
        std::wstring FileName;
        std::wstring PlayTime;
    };

    enum
    {
        Section_Library = 0,
        Section_Recent = 1,
        Section_Favorites = 2,
        Section_Count = 3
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

    enum
    {
        GridZoom_Compact = 0,
        GridZoom_Large = 1,
        GridZoom_Count = 2
    };

    enum
    {
        ShellRegion_All = 0,
        ShellRegion_EU,
        ShellRegion_USA,
        ShellRegion_Japan,
        ShellRegion_Count
    };

    enum
    {
        CoverStyle_Title = 0,
        CoverStyle_Box,
        CoverStyle_Count
    };

    enum
    {
        Column_Game = 0,
        Column_Version,
        Column_Region,
        Column_PlayTime,
        Column_Genre,
        Column_Players,
        Column_Status,
        Column_ID,
        Column_File,
        Column_Favorite,
        Column_Count
    };

    enum SHELL_HIT
    {
        Hit_None = 0,
        Hit_Search,
        Hit_SearchClear,
        Hit_ViewTable,
        Hit_ViewGridCompact,
        Hit_ViewGridLarge,
        Hit_Region,
        Hit_CoverStyle,
        Hit_Header,
        Hit_ScrollThumb,
        Hit_ScrollAbove,
        Hit_ScrollBelow,
        Hit_Section,
        Hit_Favorite,
        Hit_PlayTime,
        Hit_File,
        Hit_Item
    };

    struct COVER_ITEM
    {
        HBITMAP Bitmap;
        int Width;
        int Height;
        bool Failed;
        COVER_ITEM(void) :
            Bitmap(nullptr), Width(0), Height(0), Failed(false)
        {
        }
    };

    struct COVER_REQUEST
    {
        std::string Key;
        std::vector<std::string> Paths;
    };

    typedef std::map<std::string, COVER_ITEM> COVER_MAP;
    typedef std::map<std::string, COVER_REQUEST> COVER_REQUEST_MAP;
    typedef std::map<std::string, std::string> COVER_INDEX;

    static LRESULT CALLBACK WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
    static bool RegisterShellClass(void);

    void OnPaint(HDC hdc);
    void OnKeyDown(WPARAM wParam);
    void OnChar(WPARAM wParam);
    void OnMouseMove(int X, int Y);
    void OnMouseLeave(void);
    void UpdateHoverHint(SHELL_HIT Hit, int X, int Y);
    void OnHintTimer(void);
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
    void DrawShellLogo(HDC hdc, const RECT & rc);
    void DrawSectionTabs(HDC hdc);
    void DrawContent(HDC hdc, const RECT & rc);
    void DrawTiles(HDC hdc, const RECT & rc);
    void DrawTable(HDC hdc, const RECT & rc);
    void DrawSearchBox(HDC hdc, const RECT & rc);
    void DrawViewButtons(HDC hdc);
    void DrawRegionFilter(HDC hdc);
    void DrawCoverStyleFilter(HDC hdc);
    void DrawScrollBar(HDC hdc, const RECT & rc);
    void DrawTooltip(HDC hdc, const RECT & rc);

    SHELL_HIT HitTest(int X, int Y, const RECT & Client) const;
    int TileAt(int X, int Y) const;
    int RowAt(int X, int Y) const;
    int SectionAt(int X, int Y) const;
    int RegionAt(int X, int Y) const;
    int CoverStyleAt(int X, int Y) const;
    int HeaderAt(int X, int Y) const;
    int ScrollBarHitTest(int X, int Y, const RECT & Client) const;
    RECT ScrollBarTrack(const RECT & Client) const;
    RECT ScrollBarThumb(const RECT & Client) const;
    RECT ContentRect(const RECT & Client) const;
    int TopBarHeight(void) const;
    int TileColumns(void) const;
    int TableRowHeight(void) const;
    int TableHeaderHeight(void) const;

    void SelectCursor(int Index);
    void MoveCursor(int Delta);
    void SetViewMode(int View);
    void SetGridZoom(int Zoom);
    void DrawGridGlyph(HDC hdc, const RECT & Button, bool Large, bool Highlight);
    void SetSearchFocus(bool Focus);
    void SetRegionFilter(int Region);
    void SetCoverStyle(int Style);
    void SetSortColumn(int Column);
    void SetSection(int Section);
    void ApplyFilters(bool ResetScroll = true);
    void ClearSearch(void);
    void LaunchSelected(void);
    void ShowPlayStats(int RomIndex);
    void ScrollTo(int Offset);

    void LoadFavorites(void);
    void SaveFavorites(void) const;
    bool IsFavorite(const CRomList::ROM_INFO * Info) const;
    void ToggleFavorite(const CRomList::ROM_INFO * Info);

    bool MatchesSearch(const CRomList::ROM_INFO * Info) const;
    int RomRegion(const CRomList::ROM_INFO * Info) const;
    bool MatchesRegion(const CRomList::ROM_INFO * Info) const;
    bool MatchesFilters(const CRomList::ROM_INFO * Info) const;
    std::wstring DisplayTitle(const CRomList::ROM_INFO * Info) const;
    std::wstring MetaLine(const CRomList::ROM_INFO * Info) const;

    void UpdateTopBarRects(const RECT & Client);
    void UpdateHeaderRects(const RECT & Client);
    static void ComputeColumnWidths(int Width, int Widths[Column_Count]);

    HBITMAP LoadCover(const CRomList::ROM_INFO * Info);
    HBITMAP LoadShellLogo(void);
    void BuildCoverIndex(void);
    void ReleaseCovers(void);
    std::string CoversRoot(void) const;
    std::string CoversDirectory(void) const;
    std::string CoversDirectory(int Style) const;
    std::string CoverCacheFile(void) const;
    std::string CoverCacheFile(int Style) const;
    std::string CoverKey(const CRomList::ROM_INFO * Info) const;
    bool ResolveCoverPaths(const CRomList::ROM_INFO * Info, std::string & Key,
                           std::vector<std::string> & Paths);
    void QueueCover(const std::string & Key, const std::vector<std::string> & Paths);
    void QueueAllCovers(void);
    void StartCoverLoader(void);
    void StopCoverLoader(void);
    void NotifyCoverReady(void);
    void OnRebuildTimer(void);
    void DrawRebuildProgress(HDC hdc, const RECT & rc);
    void LoadCoverCache(DWORD CoverCount, ULARGE_INTEGER LatestWrite);
    void SaveCoverCache(DWORD CoverCount, ULARGE_INTEGER LatestWrite);
    void CoverDirectoryStamp(DWORD & Count, ULARGE_INTEGER & LatestWrite) const;
    static DWORD WINAPI CoverThreadProc(LPVOID Parameter);

    CRomBrowser & m_RomBrowser;
    HWND m_Parent;
    HWND m_hWnd;
    int m_Section;
    std::vector<std::string> m_Favorites;
    int m_ViewMode;
    int m_GridZoom;
    int m_Cursor;
    int m_SelectedRom;
    int m_HoverTile;
    int m_HoverSection;
    int m_HoverHit;
    int m_HoverRegion;
    int m_HoverCoverStyle;
    int m_RegionFilter;
    int m_CoverStyle;
    int m_SortColumn;
    bool m_SortAscending;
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
    RECT m_SectionRects[Section_Count];
    RECT m_ViewTableRect;
    RECT m_ViewCompactRect;
    RECT m_ViewLargeRect;
    RECT m_RegionRect;
    RECT m_RegionSegments[ShellRegion_Count];
    RECT m_CoverRect;
    RECT m_CoverSegments[CoverStyle_Count];
    RECT m_HeaderRects[Column_Count];
    std::wstring m_HoverHint;
    RECT m_HoverHintAnchor;
    std::wstring m_PendingHint;
    RECT m_PendingHintAnchor;
    bool m_TrackingMouseLeave;
    COVER_MAP m_Covers;
    COVER_INDEX m_CoverFiles;
    bool m_CoverIndexBuilt;
    COVER_REQUEST_MAP m_CoverRequests;
    CRITICAL_SECTION m_CoverLock;
    CRITICAL_SECTION m_CacheLock;
    HANDLE m_CoverWakeEvent;
    HANDLE m_CoverThread;
    volatile bool m_CoverStop;
    bool m_CoverLoaderStarted;
    bool m_CoverCacheDirty;
    volatile LONG m_CoverGeneration;
    bool m_RebuildActive;
    bool m_RebuildFinished;
    int m_RebuildTotal;
    int m_RebuildQueued;
    int m_RebuildDone;
    int m_RebuildFound;
    DWORD m_RebuildFinishedTick;
    HMODULE m_XInputModule;
    PJ64PLUS_XINPUTGETSTATE m_XInputGetState;
    WORD m_PrevButtons;
    UINT_PTR m_PollTimer;
    HANDLE m_PlayRegular;
    HANDLE m_PlayBold;
    HFONT m_TitleFont;
    HFONT m_UiFont;
    HFONT m_SmallFont;
    int m_TitleLineHeight;
    HBITMAP m_LogoBitmap;
    int m_LogoWidth;
    int m_LogoHeight;
    HBRUSH m_BackgroundBrush;
    HBRUSH m_SurfaceBrush;
    HBRUSH m_WellBrush;
    HBRUSH m_AccentBrush;
    HBRUSH m_SelectionBrush;
    HBRUSH m_BorderBrush;
    HBRUSH m_TextBrush;
    HBRUSH m_MutedTextBrush;
};
