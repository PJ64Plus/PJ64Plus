#pragma once

#include <string>
#include <vector>

#include "../Settings/GuiSettings.h"
#include <Project64-core/Plugins/Plugin.h>
#include <Project64/UserInterface/CheatUI.h>
#include <Project64/UserInterface/Debugger/debugger.h>
#include <Project64/UserInterface/EnhancementUI.h>
#include <Project64/UserInterface/RomBrowser.h>

class CGfxPlugin;      // Plugin that controls the rendering
class CAudioPlugin;    // Plugin for audio, need the hwnd
class CControl_Plugin; // Controller needs hwnd to see if it is the focused window
class CBaseMenu;       // Menu for the GUI
class CN64System;
class CriticalSection;
class CPJ64Plus;

// Returns the recent ROM list with entries whose file no longer exists removed.
// The stored list is rewritten when stale entries are found, so File > Recent Rom
// and the shell always show the same ROMs.
std::vector<std::string> RecentRomFiles(void);

enum
{
    WM_HIDE_CUROSR = WM_USER + 10,
    WM_MAKE_FOCUS = WM_USER + 17,
    WM_RESET_PLUGIN = WM_USER + 18,
    WM_GAME_CLOSED = WM_USER + 19,
    WM_JSAPI_ACTION = WM_USER + 41,
    WM_SHELL_REFRESH = WM_USER + 42
};

enum
{
    JSAPI_ACT_OPEN_ROM,
    JSAPI_ACT_CLOSE_ROM,
    JSAPI_ACT_RESET,
    JSAPI_ACT_PAUSE,
    JSAPI_ACT_RESUME
};

class CMainGui :
    public RenderWindow,
    public CRomBrowser,
    private CGuiSettings
{
    enum
    {
        StatusBarID = 400
    };

    enum
    {
        Timer_SetWindowPos = 1,
        Timer_RestoreShellSize = 2
    };

    struct RESET_PLUGIN
    {
        CN64System * system;
        CPlugins * plugins;
        HANDLE hEvent;
        bool res;
    };

public:
    CMainGui(bool bMainWindow, const char * WindowTitle = "");
    ~CMainGui(void);

    WPARAM ProcessAllMessages(void);
    bool ProcessGuiMessages(void);
    void EnterLogOptions(void);
    int Height(void);
    int Width(void);
    float DPIScale(HWND hWnd);

    void SetPos(int X, int Y);
    void Show(bool ShowWindow);
    void MakeWindowOnTop(bool OnTop);
    void BringToTop(void);
    void Caption(LPCWSTR Caption);
    void SaveWindowLoc(void);
    void RestoreShellWindowSize(void);

    void SetWindowMenu(CBaseMenu * Menu);
    void RefreshMenu(void);
    CBaseMenu * GetMenuClass(void)
    {
        return m_Menu;
    }

    void SetStatusText(int Panel, const wchar_t * Text);
    void ShowStatusBar(bool ShowBar);
    void RebuildCoverCache(void);

    bool ResetPluginsInUiThread(CPlugins * plugins, CN64System * System);

    void DisplayCheatsUI(bool BlockExecution);
    void DisplayEnhancements(bool BlockExecution);

    void * GetWindowHandle(void) const
    {
        return m_hMainWindow;
    }
    void * GetStatusBar(void) const;
    void * GetModuleInstance(void) const;

private:
    CMainGui(void);
    CMainGui(const CMainGui &);
    CMainGui & operator=(const CMainGui &);

    friend class CGfxPlugin;
    friend class CAudioPlugin;
    friend class CControl_Plugin;

    bool RegisterWinClass(void);
    void ChangeWinSize(long width, long height);
    void CaptureShellWindowState(void);
    void Create(const char * WindowTitle);
    void CreateStatusBar(void);
    void Resize(WPARAM fwSizeType, WORD nWidth, WORD nHeight); // Responding to WM_SIZE
    void AddRecentRom(const char * ImagePath);
    void SetWindowCaption(const wchar_t * Caption);
    void UpdateShellVisibility(void);

    void ApplyWindowTheme(void);
    void ThemeMenu(HMENU hMenu);
    void ThemeMenuItems(HMENU hMenu, int Depth = 0);
    bool DrawMenuItem(const DRAWITEMSTRUCT * DrawItem);
    void MeasureMenuItem(MEASUREITEMSTRUCT * MeasureItem);
    void PaintCustomMenuBar(HWND hWnd, HDC hdc);
    bool CustomMenuHitTest(HWND hWnd, const POINT & Cursor, int & Index);
    void ShowTopLevelMenu(HWND hWnd, int Index);

    static LRESULT CALLBACK MainGui_Proc(HWND, DWORD, WPARAM, LPARAM);
    static LRESULT CALLBACK MenuBar_Proc(HWND, DWORD, WPARAM, LPARAM);

    friend void RomBrowserListChanged(CMainGui * Gui);
    static void LoadingInProgressChanged(CMainGui * Gui);
    static void GameLoaded(CMainGui * Gui);
    static void GamePaused(CMainGui * Gui);
    static void GameCpuRunning(CMainGui * Gui);
    static void ShowStatusBarChanged(CMainGui * Gui);
    static void FullScreenChanged(CMainGui * Gui);

    CBaseMenu * m_Menu;
    HMENU m_hMenu;

    HWND m_hMainWindow, m_hStatusWnd, m_hMenuBarWnd;
    DWORD m_ThreadId;
    CPJ64Plus * m_PJ64Plus;
    HBRUSH m_MenuBrush;
    std::vector<wchar_t *> m_MenuLabels;
    int m_HotMenuItem;
    CCheatsUI m_CheatsUI;
    CEnhancementUI m_EnhancementUI;

    const bool m_bMainWindow;
    bool m_Created;
    bool m_AttachingMenu;
    bool m_MakingVisible;
    bool m_ResetPlugins;
    RESET_PLUGIN * m_ResetInfo;

    CriticalSection m_CS;

    bool m_SaveMainWindowPos;
    LONG m_SaveMainWindowTop;
    LONG m_SaveMainWindowLeft;
    bool m_ShellMaximized;
    bool m_ShellRestorePending;
    WINDOWPLACEMENT m_ShellPlacement;
    bool m_ShellPlacementValid;
};
