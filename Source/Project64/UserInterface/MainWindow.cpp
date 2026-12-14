#include "stdafx.h"

#include "MainMenu.h"
#include "PJ64Plus.h"
#include "RomInformation.h"
#include "ThemeColors.h"
#include <Project64-core/N64System/Enhancement/Enhancements.h>
#include <Project64-core/N64System/N64Disk.h>
#include <Project64-core/Settings/SettingType/SettingsType-Application.h>
#include <Project64/UserInterface/Debugger/DebuggerUI.h>
#include <Project64\UserInterface\About.h>
#include <commctrl.h>

void EnterLogOptions(HWND hwndOwner);

#pragma comment(lib, "Comctl32.lib")

namespace
{
const COLORREF ThemeBackground = RGB(0x0B, 0x0F, 0x13);
const COLORREF ThemeSurface = RGB(0x15, 0x1D, 0x23);
const COLORREF ThemeMenuSurface = RGB(0x10, 0x16, 0x1B);
const COLORREF ThemeBorder = RGB(0x2D, 0x34, 0x38);
const COLORREF ThemeAccent = RGB(0x35, 0xBD, 0xA9);
const COLORREF ThemeSelection = RGB(0x20, 0x2B, 0x34);
const COLORREF ThemeText = RGB(0xDC, 0xE4, 0xE6);
const COLORREF ThemeMuted = RGB(0x8C, 0x99, 0x9E);
const wchar_t MenuSeparatorMarker = (wchar_t)0xE000;
const wchar_t MenuIconMarker = (wchar_t)0xE001;
const wchar_t MenuSubmenuMarker = (wchar_t)0xE002;
const wchar_t MenuIconValueBase = (wchar_t)0xE100;

const UINT_PTR MenuBarHoverTimer = 0x5348;
int g_PendingMenuBarIndex = -1;
int g_OpenMenuBarIndex = -1;

void FillRectCoords(HDC hdc, int left, int top, int right, int bottom, HBRUSH brush)
{
    RECT Rect = {left, top, right, bottom};
    ::FillRect(hdc, &Rect, brush);
}

enum MenuIconIndex
{
    MenuIconFile = 0,
    MenuIconSystem,
    MenuIconOptions,
    MenuIconDebugger,
    MenuIconHelp,
    MenuIconFolderOpen,
    MenuIconPackage,
    MenuIconInfo,
    MenuIconPlay,
    MenuIconStop,
    MenuIconLanguages,
    MenuIconFolder,
    MenuIconRefresh,
    MenuIconHistory,
    MenuIconFolderClock,
    MenuIconLogOut,
    MenuIconRotate,
    MenuIconPower,
    MenuIconPause,
    MenuIconCamera,
    MenuIconGauge,
    MenuIconDisc,
    MenuIconSave,
    MenuIconUndo,
    MenuIconBookmark,
    MenuIconSparkles,
    MenuIconWand,
    MenuIconGamepad,
    MenuIconMaximize,
    MenuIconPin,
    MenuIconMonitor,
    MenuIconVolume,
    MenuIconCpu,
    MenuIconActivity,
    MenuIconSettings,
    MenuIconGithub,
    MenuIconGlobe,
    MenuIconHelpCircle,
    MenuIconCount
};

const UINT MenuIconIds[MenuIconCount] = {
    IDI_MenuFile,
    IDI_MenuSystem,
    IDI_MenuOptions,
    IDI_MenuDebugger,
    IDI_MenuHelp,
    IDI_MenuFolderOpen,
    IDI_MenuPackage,
    IDI_MenuInfo,
    IDI_MenuPlay,
    IDI_MenuStop,
    IDI_MenuLanguages,
    IDI_MenuFolder,
    IDI_MenuRefresh,
    IDI_MenuHistory,
    IDI_MenuFolderClock,
    IDI_MenuLogOut,
    IDI_MenuRotate,
    IDI_MenuPower,
    IDI_MenuPause,
    IDI_MenuCamera,
    IDI_MenuGauge,
    IDI_MenuDisc,
    IDI_MenuSave,
    IDI_MenuUndo,
    IDI_MenuBookmark,
    IDI_MenuSparkles,
    IDI_MenuWand,
    IDI_MenuGamepad,
    IDI_MenuMaximize,
    IDI_MenuPin,
    IDI_MenuMonitor,
    IDI_MenuVolume,
    IDI_MenuCpu,
    IDI_MenuActivity,
    IDI_MenuSettings,
    IDI_MenuGithub,
    IDI_MenuGlobe,
    IDI_MenuHelpCircle,
};

// Logical client size for the shell; the GFX plugin owns the game window size.
const long ShellDefaultClientWidth = 1170;
const long ShellDefaultClientHeight = 702;

std::wstring NormalizeMenuLabel(const std::wstring & Text)
{
    std::wstring Result;
    for (size_t i = 0; i < Text.length(); i++)
    {
        if (Text[i] != L'&' && Text[i] != L'\t')
        {
            Result += Text[i];
        }
    }
    return Result;
}

// Split "Open\tCtrl+O" into the display label and the shortcut text.
void SplitMenuLabel(const std::wstring & Text, std::wstring & Label, std::wstring & Shortcut)
{
    size_t Tab = Text.find(L'\t');
    if (Tab == std::wstring::npos)
    {
        Label = Text;
        Shortcut.clear();
    }
    else
    {
        Label = Text.substr(0, Tab);
        Shortcut = Text.substr(Tab + 1);
    }
    Label = NormalizeMenuLabel(Label);
    Shortcut = NormalizeMenuLabel(Shortcut);
}

struct MENU_LABEL_ICON
{
    LanguageStringID Label;
    MenuIconIndex Icon;
};

int MenuIconForLabel(const std::wstring & Text)
{
    const std::wstring Key = NormalizeMenuLabel(Text);
    static const MENU_LABEL_ICON Labels[] = {
        {MENU_FILE, MenuIconFile},
        {MENU_SYSTEM, MenuIconSystem},
        {MENU_OPTIONS, MenuIconOptions},
        {MENU_DEBUGGER, MenuIconDebugger},
        {MENU_HELP, MenuIconHelp},
        {MENU_LANGUAGE, MenuIconLanguages},
        {MENU_RECENT_ROM, MenuIconHistory},
        {MENU_RECENT_DIR, MenuIconFolderClock},
        {MENU_RESET, MenuIconRotate},
        {MENU_CURRENT_SAVE, MenuIconBookmark},
    };
    for (size_t i = 0; i < sizeof(Labels) / sizeof(Labels[0]); i++)
    {
        if (_wcsicmp(Key.c_str(), NormalizeMenuLabel(wGS(Labels[i].Label)).c_str()) == 0)
        {
            return Labels[i].Icon;
        }
    }
    return -1;
}

int MenuIconForCommand(UINT Command)
{
    switch (Command)
    {
    case ID_FILE_OPEN_ROM: return MenuIconFolderOpen;
    case ID_FILE_OPEN_COMBO: return MenuIconPackage;
    case ID_FILE_ROM_INFO: return MenuIconInfo;
    case ID_FILE_STARTEMULATION: return MenuIconPlay;
    case ID_FILE_ENDEMULATION: return MenuIconStop;
    case ID_FILE_ROMDIRECTORY: return MenuIconFolder;
    case ID_FILE_REFRESHROMLIST: return MenuIconRefresh;
    case ID_FILE_EXIT: return MenuIconLogOut;
    case ID_SYSTEM_RESET_SOFT: return MenuIconRotate;
    case ID_SYSTEM_RESET_HARD: return MenuIconPower;
    case ID_SYSTEM_PAUSE: return MenuIconPause;
    case ID_SYSTEM_BITMAP: return MenuIconCamera;
    case ID_SYSTEM_LIMITFPS: return MenuIconGauge;
    case ID_SYSTEM_SWAPDISK: return MenuIconDisc;
    case ID_SYSTEM_SAVE: return MenuIconSave;
    case ID_SYSTEM_SAVEAS: return MenuIconSave;
    case ID_SYSTEM_RESTORE: return MenuIconUndo;
    case ID_SYSTEM_LOAD: return MenuIconFolderOpen;
    case ID_SYSTEM_ENHANCEMENT: return MenuIconSparkles;
    case ID_SYSTEM_CHEAT: return MenuIconWand;
    case ID_SYSTEM_GSBUTTON: return MenuIconGamepad;
    case ID_OPTIONS_FULLSCREEN:
    case ID_OPTIONS_FULLSCREEN2: return MenuIconMaximize;
    case ID_OPTIONS_ALWAYSONTOP: return MenuIconPin;
    case ID_OPTIONS_CONFIG_GFX: return MenuIconMonitor;
    case ID_OPTIONS_CONFIG_AUDIO: return MenuIconVolume;
    case ID_OPTIONS_CONFIG_RSP: return MenuIconCpu;
    case ID_OPTIONS_CONFIG_CONT: return MenuIconGamepad;
    case ID_OPTIONS_CPU_USAGE: return MenuIconActivity;
    case ID_OPTIONS_SETTINGS: return MenuIconSettings;
    case ID_HELP_GITHUB: return MenuIconGithub;
    case ID_HELP_WEBSITE: return MenuIconGlobe;
    case ID_HELP_ABOUT: return MenuIconHelpCircle;
    case ID_OPTIONS_REBUILDCOVERS: return MenuIconRefresh;
    default: break;
    }

    if (Command >= ID_LANG_START && Command < ID_LANG_END)
    {
        return MenuIconLanguages;
    }
    if (Command >= ID_RECENT_ROM_START && Command < ID_RECENT_ROM_END)
    {
        return MenuIconHistory;
    }
    if (Command >= ID_RECENT_DIR_START && Command < ID_RECENT_DIR_END)
    {
        return MenuIconFolderClock;
    }
    if (Command >= ID_CURRENT_SAVE_1 && Command <= ID_CURRENT_SAVE_DEFAULT)
    {
        return MenuIconBookmark;
    }
    return -1;
}

bool IsDiskRomPath(const std::string & Path)
{
    if (Path.length() < 4 || Path[Path.length() - 4] != '.')
    {
        return false;
    }
    const std::string Extension = Path.substr(Path.length() - 3);
    return _stricmp(Extension.c_str(), "ndd") == 0 || _stricmp(Extension.c_str(), "d64") == 0;
}

typedef HRESULT(WINAPI * DWM_SET_WINDOW_ATTRIBUTE)(HWND, DWORD, const void *, DWORD);

struct THEME_FONT_CHECK
{
    const wchar_t * Face;
    bool Found;
};

int CALLBACK EnumThemeFontFace(const LOGFONTW * LogFont, const TEXTMETRICW *, DWORD, LPARAM Param)
{
    THEME_FONT_CHECK * Check = (THEME_FONT_CHECK *)Param;
    if (LogFont != nullptr && _wcsicmp(LogFont->lfFaceName, Check->Face) == 0)
    {
        Check->Found = true;
        return 0;
    }
    return 1;
}

bool ThemeFontAvailable(const wchar_t * Face)
{
    THEME_FONT_CHECK Check;
    Check.Face = Face;
    Check.Found = false;

    LOGFONTW LogFont;
    memset(&LogFont, 0, sizeof(LogFont));
    wcscpy_s(LogFont.lfFaceName, LF_FACESIZE, Face);

    HDC hdc = GetDC(nullptr);
    if (hdc != nullptr)
    {
        EnumFontFamiliesExW(hdc, &LogFont, EnumThemeFontFace, (LPARAM)&Check, 0);
        ReleaseDC(nullptr, hdc);
    }
    return Check.Found;
}

HFONT CreateThemeFont(int Height, int Weight)
{
    int ScaledHeight = (int)(Height * DPIScale() + 0.5f);
    const wchar_t * Face = L"Segoe UI";
    if (Weight >= FW_SEMIBOLD)
    {
        if (ThemeFontAvailable(L"Segoe UI Variable Text Semibold"))
        {
            Face = L"Segoe UI Variable Text Semibold";
        }
        else if (ThemeFontAvailable(L"Segoe UI Semibold"))
        {
            Face = L"Segoe UI Semibold";
        }
    }
    else if (ThemeFontAvailable(L"Segoe UI Variable Text"))
    {
        Face = L"Segoe UI Variable Text";
    }

    return CreateFontW(-ScaledHeight, 0, 0, 0, Weight, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Face);
}

LRESULT CALLBACK StatusBarProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR /*uIDSubclass*/, DWORD_PTR /*dwRefData*/)
{
    if (uMsg == WM_ERASEBKGND)
    {
        return 1;
    }
    if (uMsg != WM_PAINT)
    {
        return DefSubclassProc(hWnd, uMsg, wParam, lParam);
    }

    PAINTSTRUCT Paint;
    HDC hdc = BeginPaint(hWnd, &Paint);
    if (hdc == nullptr)
    {
        return 0;
    }

    RECT Rect;
    GetClientRect(hWnd, &Rect);
    HBRUSH Background = CreateSolidBrush(ThemeMenuSurface);
    FillRect(hdc, &Rect, Background);
    DeleteObject(Background);

    int Count = (int)SendMessage(hWnd, SB_GETPARTS, 0, 0);
    if (Count <= 0 || Count > 8)
    {
        Count = 1;
    }
    int Parts[8];
    Parts[Count - 1] = Rect.right;
    SendMessage(hWnd, SB_GETPARTS, Count, (LPARAM)&Parts[0]);

    HFONT Font = CreateThemeFont(11, FW_NORMAL);
    HFONT OldFont = (HFONT)SelectObject(hdc, Font);
    HBRUSH Border = CreateSolidBrush(ThemeBorder);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, ThemeText);

    RECT TopBorder = {0, 0, Rect.right, 1};
    FillRect(hdc, &TopBorder, Border);

    int Left = 0;
    for (int i = 0; i < Count; i++)
    {
        int Right = Parts[i];
        if (Right <= Left)
        {
            Right = Rect.right;
        }

        wchar_t Text[500];
        memset(Text, 0, sizeof(Text));
        LRESULT Info = SendMessageW(hWnd, SB_GETTEXTW, (WPARAM)i, (LPARAM)&Text[0]);
        int Length = (int)LOWORD((DWORD)Info);
        if (Length < 0 || Length >= (int)_countof(Text))
        {
            Length = 0;
        }
        Text[Length] = L'\0';

        RECT Item = {Left + 6, 0, Right - 6, Rect.bottom};
        DrawTextW(hdc, Text, Length, &Item, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        if (i + 1 < Count)
        {
            RECT Line = {Right - 1, 0, Right, Rect.bottom};
            FillRect(hdc, &Line, Border);
        }
        Left = Right;
    }

    SelectObject(hdc, OldFont);
    DeleteObject(Border);
    DeleteObject(Font);
    EndPaint(hWnd, &Paint);
    return 0;
}

LRESULT CALLBACK PopupMenuWindowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIDSubclass, DWORD_PTR /*dwRefData*/)
{
    if (uMsg == WM_NCPAINT || uMsg == WM_ERASEBKGND)
    {
        HDC hdc = GetWindowDC(hWnd);
        if (hdc != nullptr)
        {
            RECT Rect;
            GetWindowRect(hWnd, &Rect);
            OffsetRect(&Rect, -Rect.left, -Rect.top);
            HBRUSH Background = CreateSolidBrush(ThemeMenuSurface);
            FillRect(hdc, &Rect, Background);
            DeleteObject(Background);
            ReleaseDC(hWnd, hdc);
        }
        return 1;
    }
    if (uMsg == WM_NCDESTROY)
    {
        RemoveWindowSubclass(hWnd, PopupMenuWindowProc, uIDSubclass);
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

static void SubclassMenuWindowIfMatch(HWND hWnd, HMENU hMenu)
{
    if (hWnd == nullptr)
    {
        return;
    }

    wchar_t ClassName[64];
    if (GetClassNameW(hWnd, ClassName, _countof(ClassName)) == 0 || wcscmp(ClassName, L"#32768") != 0)
    {
        return;
    }
    if ((HMENU)SendMessageW(hWnd, MN_GETHMENU, 0, 0) == hMenu)
    {
        SetWindowSubclass(hWnd, PopupMenuWindowProc, 1, 0);
    }
}

void ThemePopupMenuWindow(HMENU hMenu)
{
    if (hMenu == nullptr)
    {
        return;
    }

    SubclassMenuWindowIfMatch(GetForegroundWindow(), hMenu);
    HWND hMenuWnd = FindWindowW(L"#32768", nullptr);
    while (hMenuWnd != nullptr)
    {
        SubclassMenuWindowIfMatch(hMenuWnd, hMenu);
        hMenuWnd = FindWindowExW(nullptr, hMenuWnd, L"#32768", nullptr);
    }
}

bool ApplyDwmTheme(HWND hWnd)
{
    HMODULE DwmApi = LoadLibraryW(L"dwmapi.dll");
    if (DwmApi == nullptr)
    {
        return false;
    }

    DWM_SET_WINDOW_ATTRIBUTE SetAttribute = (DWM_SET_WINDOW_ATTRIBUTE)GetProcAddress(DwmApi, "DwmSetWindowAttribute");
    if (SetAttribute == nullptr)
    {
        FreeLibrary(DwmApi);
        return false;
    }

    BOOL DarkMode = TRUE;
    // All three attributes must succeed. If only dark mode is applied, DWM still
    // draws light caption buttons/edges and the GDI frame fallback is required.
    bool Applied = SUCCEEDED(SetAttribute(hWnd, 20, &DarkMode, sizeof(DarkMode))); // DWMWA_USE_IMMERSIVE_DARK_MODE

    // DWMWA_CAPTION_COLOR / DWMWA_TEXT_COLOR are available on newer Windows builds.
    COLORREF CaptionColor = ThemeSurface;
    if (SUCCEEDED(SetAttribute(hWnd, 35, &CaptionColor, sizeof(CaptionColor))) == FALSE)
    {
        Applied = false;
    }
    COLORREF TextColor = ThemeText;
    if (SUCCEEDED(SetAttribute(hWnd, 36, &TextColor, sizeof(TextColor))) == FALSE)
    {
        Applied = false;
    }

    FreeLibrary(DwmApi);
    return Applied;
}

void PaintWindowFrame(HWND hWnd)
{
    HDC hdc = GetWindowDC(hWnd);
    if (hdc == nullptr)
    {
        return;
    }

    RECT Window;
    GetWindowRect(hWnd, &Window);
    int Width = Window.right - Window.left;
    int Height = Window.bottom - Window.top;
    int FrameX = GetSystemMetrics(SM_CXSIZEFRAME);
    int FrameY = GetSystemMetrics(SM_CYSIZEFRAME);
    int CaptionHeight = GetSystemMetrics(SM_CYCAPTION);

    HBRUSH Background = CreateSolidBrush(ThemeSurface);
    FillRectCoords(hdc, 0, 0, Width, FrameY, Background);
    FillRectCoords(hdc, 0, 0, FrameX, Height, Background);
    FillRectCoords(hdc, Width - FrameX, 0, Width, Height, Background);
    FillRectCoords(hdc, 0, Height - FrameY, Width, Height, Background);

    // Do not paint over the menu bar; its items are owner drawn. The caption
    // button area is included: DefWindowProc draws light system buttons there,
    // so cover them and draw themed glyphs afterwards.
    int ButtonWidth = GetSystemMetrics(SM_CXSIZE);
    int CaptionRight = Width - FrameX - ButtonWidth * 3 - 4;
    int CaptionEnd = Width - FrameX;
    FillRectCoords(hdc, FrameX, FrameY, CaptionEnd, FrameY + CaptionHeight, Background);

    HBRUSH Accent = CreateSolidBrush(ThemeAccent);
    FillRectCoords(hdc, FrameX, FrameY + CaptionHeight - 2, CaptionEnd, FrameY + CaptionHeight, Accent);

    HFONT ButtonFont = CreateThemeFont(11, FW_NORMAL);
    HFONT OldButtonFont = (HFONT)SelectObject(hdc, ButtonFont);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, ThemeMuted);
    const wchar_t * Glyphs[] = {L"\x2013", L"\x25A1", L"\x00D7"};
    for (int Button = 0; Button < 3; Button++)
    {
        RECT ButtonRect = {CaptionEnd - ButtonWidth * (3 - Button), FrameY,
                           CaptionEnd - ButtonWidth * (2 - Button), FrameY + CaptionHeight - 2};
        DrawTextW(hdc, Glyphs[Button], -1, &ButtonRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    SelectObject(hdc, OldButtonFont);
    DeleteObject(ButtonFont);

    wchar_t Title[512];
    int TitleLength = GetWindowTextW(hWnd, Title, sizeof(Title) / sizeof(Title[0]));
    if (TitleLength > 0 && CaptionRight > FrameX + 20)
    {
        HFONT Font = CreateThemeFont(13, FW_SEMIBOLD);
        HFONT OldFont = (HFONT)SelectObject(hdc, Font);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, GetForegroundWindow() == hWnd ? ThemeText : ThemeMuted);
        RECT TextRect = {FrameX + 10, FrameY, CaptionRight - 4, FrameY + CaptionHeight - 2};
        DrawTextW(hdc, Title, TitleLength, &TextRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(hdc, OldFont);
        DeleteObject(Font);
    }

    DeleteObject(Accent);
    DeleteObject(Background);
    ReleaseDC(hWnd, hdc);
}

std::wstring MenuItemText(HMENU hMenu, UINT Position)
{
    wchar_t Text[256];
    memset(Text, 0, sizeof(Text));
    GetMenuStringW(hMenu, Position, Text, sizeof(Text) / sizeof(Text[0]), MF_BYPOSITION);
    return Text;
}

// The menu icons are single-colour glyphs. Disabled entries need the same
// glyph in the muted grey, so rebuild the icon from its 32bpp colour bitmap
// with the alpha channel untouched. Drawing a HICON-derived GDI+ bitmap would
// threshold that alpha and make the thin strokes look bold again.
void DrawTintedIcon(HDC hdc, HICON Icon, int X, int Y, int Size, COLORREF Color)
{
    ICONINFO Info = {};
    if (!GetIconInfo(Icon, &Info) || Info.hbmColor == nullptr)
    {
        DrawIconEx(hdc, X, Y, Icon, Size, Size, 0, nullptr, DI_NORMAL);
        return;
    }

    BITMAP Bitmap = {};
    if (GetObject(Info.hbmColor, sizeof(Bitmap), &Bitmap) == 0 || Bitmap.bmBitsPixel != 32)
    {
        DeleteObject(Info.hbmColor);
        DeleteObject(Info.hbmMask);
        DrawIconEx(hdc, X, Y, Icon, Size, Size, 0, nullptr, DI_NORMAL);
        return;
    }

    BITMAPINFO Header = {};
    Header.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    Header.bmiHeader.biWidth = Bitmap.bmWidth;
    Header.bmiHeader.biHeight = -Bitmap.bmHeight;
    Header.bmiHeader.biPlanes = 1;
    Header.bmiHeader.biBitCount = 32;
    Header.bmiHeader.biCompression = BI_RGB;

    const int PixelCount = Bitmap.bmWidth * Bitmap.bmHeight;
    std::vector<DWORD> Pixels(PixelCount);
    HDC Screen = GetDC(nullptr);
    const int Lines = GetDIBits(Screen, Info.hbmColor, 0, Bitmap.bmHeight, Pixels.data(), &Header, DIB_RGB_COLORS);
    ReleaseDC(nullptr, Screen);

    const DWORD R = GetRValue(Color) << 16;
    const DWORD G = GetGValue(Color) << 8;
    const DWORD B = GetBValue(Color);
    for (int i = 0; i < PixelCount; i++)
    {
        Pixels[i] = (Pixels[i] & 0xFF000000) | R | G | B;
    }

    void * Bits = nullptr;
    HBITMAP Tinted = CreateDIBSection(hdc, &Header, DIB_RGB_COLORS, &Bits, nullptr, 0);
    HICON TintedIcon = nullptr;
    if (Tinted != nullptr && Bits != nullptr && Lines == Bitmap.bmHeight)
    {
        memcpy(Bits, Pixels.data(), PixelCount * sizeof(DWORD));
        ICONINFO TintedInfo = Info;
        TintedInfo.hbmColor = Tinted;
        TintedIcon = CreateIconIndirect(&TintedInfo);
    }

    if (TintedIcon != nullptr)
    {
        DrawIconEx(hdc, X, Y, TintedIcon, Size, Size, 0, nullptr, DI_NORMAL);
        DestroyIcon(TintedIcon);
    }
    else
    {
        DrawIconEx(hdc, X, Y, Icon, Size, Size, 0, nullptr, DI_NORMAL);
    }

    if (Tinted != nullptr)
    {
        DeleteObject(Tinted);
    }
    DeleteObject(Info.hbmColor);
    DeleteObject(Info.hbmMask);
}

int CustomMenuHeight(HWND hWnd)
{
    HDC hdc = GetDC(hWnd);
    if (hdc == nullptr)
    {
        return 40;
    }
    int Dpi = GetDeviceCaps(hdc, LOGPIXELSX);
    ReleaseDC(hWnd, hdc);
    return (int)(40 * Dpi / 96.0f + 0.5f);
}

struct CUSTOM_MENU_ITEM
{
    RECT Rect;
    bool Enabled;
    UINT IconId;
    std::wstring Label;
};

std::vector<CUSTOM_MENU_ITEM> BuildCustomMenuItems(HWND hWnd, HMENU hMenu)
{
    std::vector<CUSTOM_MENU_ITEM> Items;
    if (hMenu == nullptr)
    {
        return Items;
    }

    HDC hdc = GetDC(hWnd);
    if (hdc == nullptr)
    {
        return Items;
    }
    float Scale = GetDeviceCaps(hdc, LOGPIXELSX) / 96.0f;
    HFONT Font = CreateThemeFont(13, FW_NORMAL);
    HFONT OldFont = (HFONT)SelectObject(hdc, Font);

    int Left = 0;
    int Count = GetMenuItemCount(hMenu);
    for (int Position = 0; Position < Count; Position++)
    {
        MENUITEMINFOW Info;
        memset(&Info, 0, sizeof(Info));
        Info.cbSize = sizeof(Info);
        Info.fMask = MIIM_FTYPE | MIIM_STATE | MIIM_SUBMENU | MIIM_DATA;
        if (!GetMenuItemInfoW(hMenu, Position, TRUE, &Info))
        {
            continue;
        }
        if ((Info.fType & MFT_SEPARATOR) != 0 || (Info.fType & MFT_OWNERDRAW) == 0 || Info.dwItemData == 0)
        {
            continue;
        }

        wchar_t * Stored = (wchar_t *)Info.dwItemData;
        int Icon = -1;
        if (Stored[0] == MenuIconMarker)
        {
            int Index = (int)(Stored[1] - MenuIconValueBase);
            if (Index >= 0 && Index < MenuIconCount)
            {
                Icon = Index;
            }
            Stored += 2;
        }
        else
        {
            Icon = MenuIconForLabel(Stored);
        }
        std::wstring Label = NormalizeMenuLabel(Stored);
        RECT TextRect = {0, 0, 0, 0};
        DrawTextW(hdc, Label.c_str(), -1, &TextRect, DT_CALCRECT | DT_SINGLELINE);
        int Width = (int)(TextRect.right - TextRect.left + (Icon >= 0 ? 72 : 32) * Scale + 0.5f);

        CUSTOM_MENU_ITEM Item;
        Item.Rect = {Left, 0, Left + Width, CustomMenuHeight(hWnd)};
        Item.Enabled = (Info.fState & (MFS_DISABLED | MFS_GRAYED)) == 0;
        Item.IconId = Icon >= 0 ? MenuIconIds[Icon] : 0;
        Item.Label = Label;
        Items.push_back(Item);
        Left += Width;
    }

    SelectObject(hdc, OldFont);
    DeleteObject(Font);
    ReleaseDC(hWnd, hdc);
    return Items;
}
} // namespace

LRESULT CALLBACK MainGui_Proc(HWND WndHandle, DWORD uMsg, DWORD wParam, DWORD lParam);
LRESULT CALLBACK MenuBar_Proc(HWND WndHandle, DWORD uMsg, DWORD wParam, DWORD lParam);

CMainGui::CMainGui(bool bMainWindow, const char * WindowTitle) :
    CRomBrowser(m_hMainWindow),
    m_ThreadId(GetCurrentThreadId()),
    m_bMainWindow(bMainWindow),
    m_Created(false),
    m_AttachingMenu(false),
    m_MakingVisible(false),
    m_ResetPlugins(false),
    m_ResetInfo(nullptr),
    m_PJ64Plus(nullptr),
    m_MenuBrush(CreateSolidBrush(ThemeMenuSurface)),
    m_HotMenuItem(-1)
{
    m_Menu = nullptr;
    m_hMenu = nullptr;

    m_hMainWindow = 0;
    m_hStatusWnd = 0;
    m_hMenuBarWnd = 0;
    m_SaveMainWindowPos = false;
    m_SaveMainWindowTop = 0;
    m_SaveMainWindowLeft = 0;
    m_ShellMaximized = false;
    m_ShellRestorePending = false;
    memset(&m_ShellPlacement, 0, sizeof(m_ShellPlacement));
    m_ShellPlacement.length = sizeof(m_ShellPlacement);
    m_ShellPlacementValid = false;

    if (m_bMainWindow)
    {
        g_Settings->RegisterChangeCB(RomList_GameDirRecursive, this, (CSettings::SettingChangedFunc)RomBrowserListChanged);
        g_Settings->RegisterChangeCB(RomList_ShowFileExtensions, this, (CSettings::SettingChangedFunc)RomBrowserListChanged);
        g_Settings->RegisterChangeCB(GameRunning_LoadingInProgress, this, (CSettings::SettingChangedFunc)LoadingInProgressChanged);
        g_Settings->RegisterChangeCB(GameRunning_CPU_Running, this, (CSettings::SettingChangedFunc)GameCpuRunning);
        g_Settings->RegisterChangeCB(GameRunning_CPU_Paused, this, (CSettings::SettingChangedFunc)GamePaused);
        g_Settings->RegisterChangeCB(Game_File, this, (CSettings::SettingChangedFunc)GameLoaded);
        g_Settings->RegisterChangeCB((SettingID)UserInterface_ShowStatusBar, this, (CSettings::SettingChangedFunc)ShowStatusBarChanged);
        g_Settings->RegisterChangeCB((SettingID)UserInterface_InFullScreen, this, (CSettings::SettingChangedFunc)FullScreenChanged);
    }

    // If this fails then it has already been created
    RegisterWinClass();
    Create(WindowTitle);
}

CMainGui::~CMainGui(void)
{
    WriteTrace(TraceUserInterface, TraceDebug, "Start");
    if (m_bMainWindow)
    {
        g_Settings->UnregisterChangeCB(RomList_GameDirRecursive, this, (CSettings::SettingChangedFunc)RomBrowserListChanged);
        g_Settings->UnregisterChangeCB(RomList_ShowFileExtensions, this, (CSettings::SettingChangedFunc)RomBrowserListChanged);
        g_Settings->UnregisterChangeCB(GameRunning_LoadingInProgress, this, (CSettings::SettingChangedFunc)LoadingInProgressChanged);
        g_Settings->UnregisterChangeCB(GameRunning_CPU_Running, this, (CSettings::SettingChangedFunc)GameCpuRunning);
        g_Settings->UnregisterChangeCB(GameRunning_CPU_Paused, this, (CSettings::SettingChangedFunc)GamePaused);
        g_Settings->UnregisterChangeCB(Game_File, this, (CSettings::SettingChangedFunc)GameLoaded);
        g_Settings->UnregisterChangeCB((SettingID)UserInterface_ShowStatusBar, this, (CSettings::SettingChangedFunc)ShowStatusBarChanged);
        g_Settings->UnregisterChangeCB((SettingID)UserInterface_InFullScreen, this, (CSettings::SettingChangedFunc)FullScreenChanged);
    }
    if (m_PJ64Plus != nullptr)
    {
        delete m_PJ64Plus;
        m_PJ64Plus = nullptr;
    }
    for (size_t i = 0; i < m_MenuLabels.size(); i++)
    {
        delete[] m_MenuLabels[i];
    }
    m_MenuLabels.clear();
    if (m_MenuBrush != nullptr)
    {
        DeleteObject(m_MenuBrush);
        m_MenuBrush = nullptr;
    }
    if (m_hMainWindow)
    {
        DestroyWindow(m_hMainWindow);
    }
    WriteTrace(TraceUserInterface, TraceDebug, "Done");
}

bool CMainGui::RegisterWinClass(void)
{
    std::wstring VersionDisplay = stdstr_f("PJ64+ %s", VER_FILE_VERSION_STR).ToUTF16();

    WNDCLASS wcl;

    wcl.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
    wcl.cbClsExtra = 0;
    wcl.cbWndExtra = 0;
    wcl.hIcon = LoadIcon(GetModuleHandle(nullptr), MAKEINTRESOURCE(IDI_PJ64_Icon));
    wcl.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wcl.hInstance = GetModuleHandle(nullptr);

    wcl.lpfnWndProc = (WNDPROC)MainGui_Proc;
    wcl.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wcl.lpszMenuName = nullptr;
    wcl.lpszClassName = VersionDisplay.c_str();
    if (RegisterClass(&wcl) == 0) return false;

    WNDCLASS MenuClass;
    memset(&MenuClass, 0, sizeof(MenuClass));
    MenuClass.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
    MenuClass.lpfnWndProc = (WNDPROC)MenuBar_Proc;
    MenuClass.hInstance = GetModuleHandle(nullptr);
    MenuClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
    MenuClass.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    MenuClass.lpszClassName = L"PJ64PlusMenuBar";
    RegisterClass(&MenuClass);
    return true;
}

std::vector<std::string> RecentRomFiles(void)
{
    std::vector<std::string> Files;
    size_t StoredCount = 0;

    size_t MaxFiles = UISettingsLoadDword(File_RecentGameFileCount);
    for (size_t i = 0; i < MaxFiles; i++)
    {
        stdstr RecentFile = UISettingsLoadStringIndex(File_RecentGameFileIndex, (int32_t)i);
        if (RecentFile.empty())
        {
            break;
        }
        StoredCount++;
        if (CPath(RecentFile.c_str()).Exists())
        {
            Files.push_back(RecentFile);
        }
    }

    // Deleted or moved ROMs used to linger in File > Recent Rom because only the
    // shell matched entries against the ROM list. Rewrite the stored list so both
    // views see the same entries and the menu numbering stays contiguous.
    if (Files.size() != StoredCount)
    {
        size_t Index = 0;
        for (; Index < Files.size(); Index++)
        {
            UISettingsSaveStringIndex(File_RecentGameFileIndex, (int32_t)Index, Files[Index]);
        }
        for (; Index < StoredCount; Index++)
        {
            UISettingsDeleteSettingIndex(File_RecentGameFileIndex, (int32_t)Index);
        }
    }

    return Files;
}

void CMainGui::AddRecentRom(const char * ImagePath)
{
    if (HIWORD(ImagePath) == NULL)
    {
        return;
    }

    // Get information about the stored ROM list
    size_t MaxRememberedFiles = UISettingsLoadDword(File_RecentGameFileCount);
    strlist RecentGames;
    size_t i;
    std::vector<std::string> ExistingFiles = RecentRomFiles();
    for (i = 0; i < ExistingFiles.size(); i++)
    {
        RecentGames.push_back(ExistingFiles[i]);
    }

    // See if the directory is already in the list, if so then move it to the top of the list
    strlist::iterator iter;
    for (iter = RecentGames.begin(); iter != RecentGames.end(); iter++)
    {
        if (_stricmp(ImagePath, iter->c_str()) != 0)
        {
            continue;
        }
        RecentGames.erase(iter);
        break;
    }
    RecentGames.push_front(ImagePath);
    if (RecentGames.size() > MaxRememberedFiles)
    {
        RecentGames.pop_back();
    }

    for (i = 0, iter = RecentGames.begin(); iter != RecentGames.end(); iter++, i++)
    {
        UISettingsSaveStringIndex(File_RecentGameFileIndex, (int32_t)((UINT_PTR)i), *iter);
    }
}

void CMainGui::SetWindowCaption(const wchar_t * title)
{
    static const size_t TITLE_SIZE = 256;
    wchar_t WinTitle[TITLE_SIZE];

    // The app name always comes first; a loaded game is appended after it.
    std::wstring AppName = stdstr(g_Settings->LoadStringVal(Setting_ApplicationName)).ToUTF16();
    if (title != nullptr && title[0] != 0)
    {
        _snwprintf(WinTitle, TITLE_SIZE, L"%s  |  Rom: %s", AppName.c_str(), title);
    }
    else
    {
        _snwprintf(WinTitle, TITLE_SIZE, L"%s", AppName.c_str());
    }
    WinTitle[TITLE_SIZE - 1] = 0;
    Caption(WinTitle);
}

void CMainGui::UpdateShellVisibility(void)
{
    if (m_PJ64Plus == nullptr)
    {
        return;
    }

    // The shell is the only ROM browser. It stays visible whenever no game is
    // running; there is no classic list and no user toggle anymore.
    const bool ShowShell = !g_Settings->LoadBool(GameRunning_CPU_Running);
    m_PJ64Plus->Show(ShowShell);

    // The custom menu bar is a separate child window. Keep it available while a
    // game runs in a window so Options/System/Debugger/Help stay reachable; the
    // graphics plugins reserve room for it above the game image. In fullscreen
    // the menu bar must stay hidden so it never covers the game.
    const bool ShowMenuBar = ShowShell || !UISettingsLoadBool(UserInterface_InFullScreen);
    if (m_hMenuBarWnd != nullptr)
    {
        ShowWindow(m_hMenuBarWnd, ShowMenuBar ? SW_SHOW : SW_HIDE);
    }
}

void CMainGui::LoadingInProgressChanged(CMainGui * Gui)
{
    Gui->RefreshMenu();
    if (g_Settings->LoadBool(GameRunning_LoadingInProgress))
    {
        // Authoritative snapshot: taken before any plugin can resize/unmaximize
        // the window, so the shell can return to exactly this state afterwards.
        if (!Gui->m_ShellRestorePending)
        {
            Gui->CaptureShellWindowState();
        }
        Gui->m_ShellRestorePending = true;
        return;
    }
    if (g_Settings->LoadStringVal(Game_File).length() == 0)
    {
        Gui->m_ShellRestorePending = false;
        Notify().WindowMode();
        Gui->UpdateShellVisibility();
        Gui->MakeWindowOnTop(false);
    }
}

void CMainGui::GameLoaded(CMainGui * Gui)
{
    stdstr FileLoc = g_Settings->LoadStringVal(Game_File);
    if (FileLoc.length() > 0)
    {
        WriteTrace(TraceUserInterface, TraceDebug, "Add recent ROM");
        Gui->AddRecentRom(FileLoc.c_str());
        Gui->SetWindowCaption(stdstr(g_Settings->LoadStringVal(Rdb_GoodName)).ToUTF16().c_str());

        // LoadingInProgressChanged already froze the shell state before any
        // plugin touched the window; keep the restore armed.
        Gui->m_ShellRestorePending = true;
    }
}

void CMainGui::GamePaused(CMainGui * Gui)
{
    Gui->RefreshMenu();
}

void CMainGui::GameCpuRunning(CMainGui * Gui)
{
    if (g_Settings->LoadBool(GameRunning_CPU_Running))
    {
        // A game is taking over the window; keep the shell size for later restore.
        Gui->m_ShellRestorePending = true;
        Gui->MakeWindowOnTop(UISettingsLoadBool(UserInterface_AlwaysOnTop));
        Gui->UpdateShellVisibility();
        if (UISettingsLoadBool(Setting_AutoFullscreen))
        {
            WriteTrace(TraceUserInterface, TraceDebug, "15");
            CIniFile RomIniFile(g_Settings->LoadStringVal(SupportFile_RomDatabase).c_str());
            std::string Status = UISettingsLoadStringVal(Rdb_Status);

            char String[100];
            RomIniFile.GetString("ROM Status", stdstr_f("%s.AutoFullScreen", Status.c_str()).c_str(), "true", String, sizeof(String));
            if (_stricmp(String, "true") == 0)
            {
                g_Notify->ChangeFullScreen();
            }
        }
        Gui->RefreshMenu();
        Gui->BringToTop();
    }
    else
    {
        if (Gui->m_CheatsUI.m_hWnd != nullptr)
        {
            Gui->m_CheatsUI.SendMessage(WM_COMMAND, MAKELONG(IDCANCEL, 0));
        }
        PostMessage(Gui->m_hMainWindow, WM_GAME_CLOSED, 0, 0);
    }
}

void CMainGui::FullScreenChanged(CMainGui * Gui)
{
    // Entering or leaving fullscreen changes whether the custom menu bar must
    // be shown while a game is running.
    if (Gui != nullptr)
    {
        Gui->UpdateShellVisibility();
    }
}

void CMainGui::ShowStatusBarChanged(CMainGui * Gui)
{
    if (!Gui->bCPURunning())
    {
        ShowWindow(Gui->m_hStatusWnd, g_Settings->LoadBool((SettingID)UserInterface_ShowStatusBar) ? SW_SHOW : SW_HIDE);

        RECT rc;
        GetClientRect(Gui->m_hMainWindow, &rc);
        Gui->Resize((WORD)SIZE_RESTORED, (WORD)(rc.right - rc.left), (WORD)(rc.bottom - rc.top));
    }
}

void RomBrowserListChanged(CMainGui * Gui)
{
    Gui->RefreshRomList();
    if (Gui->m_PJ64Plus != nullptr)
    {
        Gui->m_PJ64Plus->Refresh();
    }
}

void CMainGui::ChangeWinSize(long width, long height)
{
    CGuard Guard(m_CS);
    WINDOWPLACEMENT wndpl;
    RECT rc1, swrect;

    wndpl.length = sizeof(wndpl);
    GetWindowPlacement(m_hMainWindow, &wndpl);

    if (m_hStatusWnd != nullptr && IsWindowVisible(m_hStatusWnd))
    {
        GetClientRect(m_hStatusWnd, &swrect);
        SetRect(&rc1, 0, 0, width, height + swrect.bottom);
    }
    else
    {
        SetRect(&rc1, 0, 0, width, height);
    }

    AdjustWindowRectEx(&rc1, GetWindowLong(m_hMainWindow, GWL_STYLE), FALSE, GetWindowLong(m_hMainWindow, GWL_EXSTYLE));
    rc1.bottom += CustomMenuHeight(m_hMainWindow);

    MoveWindow(m_hMainWindow, wndpl.rcNormalPosition.left, wndpl.rcNormalPosition.top, rc1.right - rc1.left, rc1.bottom - rc1.top, TRUE);
}

void CMainGui::CaptureShellWindowState(void)
{
    if (m_hMainWindow == nullptr || !IsWindow(m_hMainWindow))
    {
        return;
    }

    m_ShellMaximized = IsZoomed(m_hMainWindow) != FALSE;

    WINDOWPLACEMENT placement;
    memset(&placement, 0, sizeof(placement));
    placement.length = sizeof(placement);
    if (GetWindowPlacement(m_hMainWindow, &placement))
    {
        m_ShellPlacement = placement;
        m_ShellPlacementValid = true;
    }
}

void CMainGui::RestoreShellWindowSize(void)
{
    if (m_hMainWindow == nullptr || !IsWindow(m_hMainWindow))
    {
        return;
    }

    if (!m_ShellRestorePending || g_Settings->LoadBool(GameRunning_CPU_Running) ||
        g_Settings->LoadBool(GameRunning_LoadingInProgress))
    {
        return;
    }

    if (m_ShellPlacementValid)
    {
        const bool WantMaximized = m_ShellPlacement.showCmd == SW_SHOWMAXIMIZED;
        WINDOWPLACEMENT Current;
        memset(&Current, 0, sizeof(Current));
        Current.length = sizeof(Current);
        if (GetWindowPlacement(m_hMainWindow, &Current))
        {
            const bool IsMaximized = Current.showCmd == SW_SHOWMAXIMIZED;
            if (WantMaximized)
            {
                // Restoring a maximized placement on an already maximized
                // window makes it visibly restore and maximize again, so skip
                // that second pass.
                if (IsMaximized)
                {
                    return;
                }
            }
            else if (!IsMaximized && EqualRect(&Current.rcNormalPosition, &m_ShellPlacement.rcNormalPosition))
            {
                // Already back at the exact pre-game size and position.
                return;
            }
        }

        // One call restores the exact pre-game geometry, including a maximized
        // window. Using the captured placement instead of the default client
        // size also brings back a manually resized shell window.
        WINDOWPLACEMENT Target = m_ShellPlacement;
        Target.length = sizeof(Target);
        Target.flags = 0;
        Target.showCmd = WantMaximized ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL;
        if (!WantMaximized && IsZoomed(m_hMainWindow))
        {
            // Clear the maximized style explicitly first; SetWindowPlacement
            // already does this, but a stale WS_MAXIMIZE must never survive.
            ShowWindow(m_hMainWindow, SW_RESTORE);
        }
        SetWindowPlacement(m_hMainWindow, &Target);
        return;
    }

    // No snapshot available (for example when a game was started from the
    // command line); fall back to the default shell size.
    if (m_ShellMaximized)
    {
        // SW_RESTORE first also recovers a minimized or fullscreen-style window
        // before re-applying the maximized shell state.
        ShowWindow(m_hMainWindow, SW_RESTORE);
        ShowWindow(m_hMainWindow, SW_MAXIMIZE);
        return;
    }
    if (IsIconic(m_hMainWindow))
    {
        return;
    }
    if (IsZoomed(m_hMainWindow))
    {
        ShowWindow(m_hMainWindow, SW_RESTORE);
    }

    float Scale = DPIScale(m_hMainWindow);
    ChangeWinSize(long(ShellDefaultClientWidth * Scale), long(ShellDefaultClientHeight * Scale));
}

void * CMainGui::GetStatusBar(void) const
{
    return g_Settings->LoadBool((SettingID)UserInterface_ShowStatusBar) ? m_hStatusWnd : nullptr;
}

void * CMainGui::GetModuleInstance(void) const
{
    return GetModuleHandle(nullptr);
}

bool CMainGui::ResetPluginsInUiThread(CPlugins * plugins, CN64System * System)
{
    RESET_PLUGIN info;
    info.system = System;
    info.plugins = plugins;
    info.hEvent = CreateEvent(nullptr, TRUE, FALSE, nullptr);
    bool bRes = true;
    if (info.hEvent)
    {
        PostMessage(m_hMainWindow, WM_RESET_PLUGIN, (WPARAM)&bRes, (LPARAM)&info);
#ifdef _DEBUG
        DWORD dwRes = WaitForSingleObject(info.hEvent, INFINITE);
#else
        DWORD dwRes = WaitForSingleObject(info.hEvent, 5000);
#endif
        dwRes = dwRes;
        CloseHandle(info.hEvent);
    }
    else
    {
        WriteTrace(TraceUserInterface, TraceError, "Failed to create event");
        bRes = false;
    }
    Notify().RefreshMenu();
    return bRes;
}

void CMainGui::DisplayCheatsUI(bool BlockExecution)
{
    m_CheatsUI.Display(m_hMainWindow, BlockExecution);
}

void CMainGui::DisplayEnhancements(bool BlockExecution)
{
    m_EnhancementUI.Display(m_hMainWindow, BlockExecution);
}

void CMainGui::BringToTop(void)
{
    CGuard Guard(m_CS);
    SetForegroundWindow(m_hMainWindow);
    SetFocus(GetDesktopWindow());
    Sleep(100);
    SetFocus(m_hMainWindow);
}

void CMainGui::MakeWindowOnTop(bool OnTop)
{
    CGuard Guard(m_CS);
    SetWindowPos(m_hMainWindow, OnTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOREDRAW);
}

void CMainGui::Caption(LPCWSTR Caption)
{
    CGuard Guard(m_CS);
    SetWindowText(m_hMainWindow, Caption);
}

void CMainGui::Create(const char * WindowTitle)
{
    stdstr_f VersionDisplay("PJ64+ %s", VER_FILE_VERSION_STR);
    m_hMainWindow = CreateWindowEx(WS_EX_ACCEPTFILES, VersionDisplay.ToUTF16().c_str(), stdstr(WindowTitle).ToUTF16().c_str(), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 5, 5, 640, 480,
                                   nullptr, nullptr, GetModuleHandle(nullptr), this);
    m_Created = m_hMainWindow != nullptr;
}

void CMainGui::CreateStatusBar(void)
{
    m_hStatusWnd = (HWND)CreateStatusWindow(WS_CHILD | WS_VISIBLE, L"", m_hMainWindow, StatusBarID);
    PJ64PlusTheme::DisableControlTheme(m_hStatusWnd);
    SetWindowSubclass(m_hStatusWnd, StatusBarProc, 1, 0);
    SendMessage((HWND)m_hStatusWnd, SB_SETBKCOLOR, 0, (LPARAM)ThemeMenuSurface);
    SendMessage((HWND)m_hStatusWnd, SB_SETTEXT, 0, (LPARAM) "");
    ShowWindow(m_hStatusWnd, g_Settings->LoadBool((SettingID)UserInterface_ShowStatusBar) ? SW_SHOW : SW_HIDE);
}

WPARAM CMainGui::ProcessAllMessages(void)
{
    MSG msg;

    while (GetMessage(&msg, nullptr, 0, 0))
    {
        if (m_ResetPlugins)
        {
            m_ResetPlugins = false;
            m_ResetInfo->res = m_ResetInfo->plugins->Reset(m_ResetInfo->system);
            SetEvent(m_ResetInfo->hEvent);
            m_ResetInfo = nullptr;
        }
        if ((m_CheatsUI.m_hWnd != nullptr && IsDialogMessage(m_CheatsUI.m_hWnd, &msg)) || (m_EnhancementUI.m_hWnd != nullptr && IsDialogMessage(m_EnhancementUI.m_hWnd, &msg)))
        {
            continue;
        }
        if ((m_PJ64Plus == nullptr || !m_PJ64Plus->IsTextInputActive()) &&
            m_Menu->ProcessAccelerator(m_hMainWindow, &msg))
        {
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return msg.wParam;
}

bool CMainGui::ProcessGuiMessages(void)
{
    MSG msg;

    while (PeekMessage(&msg, nullptr, 0, 0, PM_NOREMOVE))
    {
        if (m_ResetPlugins)
        {
            m_ResetPlugins = false;
        }
        if (msg.message == WM_QUIT)
        {
            return true;
        }
        PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE);
        if ((m_PJ64Plus == nullptr || !m_PJ64Plus->IsTextInputActive()) &&
            m_Menu->ProcessAccelerator(m_hMainWindow, &msg))
        {
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return false;
}

void CMainGui::Resize(WPARAM /*fwSizeType*/, WORD nWidth, WORD nHeight)
{
    RECT clrect, swrect;
    GetClientRect(m_hMainWindow, &clrect);
    GetClientRect(m_hStatusWnd, &swrect);

    int Parts[2];
    Parts[0] = (int)(nWidth - 135 * DPIScale(m_hStatusWnd));
    Parts[1] = nWidth;

    SendMessage(m_hStatusWnd, SB_SETPARTS, 2, (LPARAM)&Parts[0]);
    MoveWindow(m_hStatusWnd, 0, clrect.bottom - swrect.bottom, nWidth, nHeight, TRUE);

    int MenuHeight = CustomMenuHeight(m_hMainWindow);
    if (m_hMenuBarWnd != nullptr)
    {
        SetWindowPos(m_hMenuBarWnd, HWND_TOP, 0, 0, nWidth, MenuHeight, SWP_NOACTIVATE);
    }

    if (m_PJ64Plus != nullptr)
    {
        m_PJ64Plus->Resize(nWidth, clrect.bottom - swrect.bottom - MenuHeight, MenuHeight);
    }
}

void CMainGui::Show(bool Visible)
{
    m_MakingVisible = true;

    CGuard Guard(m_CS);
    if (m_hMainWindow)
    {
        ShowWindow(m_hMainWindow, Visible ? SW_SHOW : SW_HIDE);
    }

    m_MakingVisible = false;
}

void CMainGui::EnterLogOptions(void)
{
    ::EnterLogOptions(m_hMainWindow);
}

int CMainGui::Height(void)
{
    if (!m_hMainWindow)
    {
        return 0;
    }

    RECT rect;
    GetWindowRect(m_hMainWindow, &rect);
    return rect.bottom - rect.top;
}

int CMainGui::Width(void)
{
    if (!m_hMainWindow)
    {
        return 0;
    }

    RECT rect;
    GetWindowRect(m_hMainWindow, &rect);
    return rect.right - rect.left;
}

float CMainGui::DPIScale(HWND hWnd)
{
    return CClientDC(hWnd).GetDeviceCaps(LOGPIXELSX) / 96.0f;
}

void CMainGui::SetPos(int X, int Y)
{
    SetWindowPos(m_hMainWindow, nullptr, X, Y, 0, 0, SWP_NOZORDER | SWP_NOSIZE);
}

void CMainGui::SetWindowMenu(CBaseMenu * Menu)
{
    m_AttachingMenu = true;

    HMENU hMenu = nullptr;
    {
        CGuard Guard(m_CS);
        m_Menu = Menu;
        hMenu = (HMENU)Menu->GetHandle();
    }

    m_hMenu = hMenu;
    if (hMenu)
    {
        ThemeMenu(hMenu);
        if (IsWindow(m_hMenuBarWnd))
        {
            InvalidateRect(m_hMenuBarWnd, nullptr, FALSE);
        }
    }

    m_AttachingMenu = false;
}

void CMainGui::RefreshMenu(void)
{
    if (!m_Menu)
    {
        return;
    }
    m_Menu->ResetMenu();
}

void CMainGui::ThemeMenu(HMENU hMenu)
{
    if (hMenu == nullptr)
    {
        return;
    }

    for (size_t i = 0; i < m_MenuLabels.size(); i++)
    {
        delete[] m_MenuLabels[i];
    }
    m_MenuLabels.clear();
    m_HotMenuItem = -1;

    MENUINFO MenuInfo;
    memset(&MenuInfo, 0, sizeof(MenuInfo));
    MenuInfo.cbSize = sizeof(MenuInfo);
    MenuInfo.fMask = MIM_BACKGROUND | MIM_APPLYTOSUBMENUS;
    MenuInfo.hbrBack = m_MenuBrush;
    SetMenuInfo(hMenu, &MenuInfo);

    ThemeMenuItems(hMenu, 0);
}

void CMainGui::ThemeMenuItems(HMENU hMenu, int Depth)
{
    int Count = GetMenuItemCount(hMenu);
    for (int Position = 0; Position < Count; Position++)
    {
        MENUITEMINFOW Info;
        memset(&Info, 0, sizeof(Info));
        Info.cbSize = sizeof(Info);
        Info.fMask = MIIM_FTYPE | MIIM_SUBMENU | MIIM_ID;
        if (!GetMenuItemInfoW(hMenu, Position, TRUE, &Info))
        {
            continue;
        }

        if ((Info.fType & MFT_SEPARATOR) != 0)
        {
            // Separators are owner drawn too; otherwise user32 paints a light
            // etched line between the dark themed items.
            wchar_t * Separator = new wchar_t[2];
            Separator[0] = MenuSeparatorMarker;
            Separator[1] = L'\0';
            Info.fMask = MIIM_FTYPE | MIIM_DATA;
            Info.fType |= MFT_OWNERDRAW;
            Info.dwItemData = (ULONG_PTR)Separator;
            SetMenuItemInfoW(hMenu, Position, TRUE, &Info);
            m_MenuLabels.push_back(Separator);
            continue;
        }

        if (Info.hSubMenu != nullptr)
        {
            ThemeMenuItems(Info.hSubMenu, Depth + 1);
        }

        std::wstring Text = MenuItemText(hMenu, Position);
        std::wstring Stored;
        if (Depth > 0 && Info.hSubMenu != nullptr)
        {
            Stored += MenuSubmenuMarker;
        }
        int Icon = -1;
        if (Depth <= 1)
        {
            Icon = MenuIconForLabel(Text);
            if (Icon < 0 && Depth == 1)
            {
                Icon = MenuIconForCommand(Info.wID);
            }
        }
        if (Icon >= 0)
        {
            Stored += MenuIconMarker;
            Stored += (wchar_t)(MenuIconValueBase + Icon);
        }
        Stored += Text;

        wchar_t * Label = new wchar_t[Stored.length() + 1];
        memcpy(Label, Stored.c_str(), (Stored.length() + 1) * sizeof(wchar_t));

        Info.fMask = MIIM_FTYPE | MIIM_DATA;
        Info.fType |= MFT_OWNERDRAW;
        Info.dwItemData = (ULONG_PTR)Label;
        SetMenuItemInfoW(hMenu, Position, TRUE, &Info);
        m_MenuLabels.push_back(Label);
    }
}

void CMainGui::MeasureMenuItem(MEASUREITEMSTRUCT * MeasureItem)
{
    if (MeasureItem == nullptr || MeasureItem->itemData == 0)
    {
        return;
    }

    wchar_t * Label = (wchar_t *)MeasureItem->itemData;
    if (Label[0] == MenuSubmenuMarker)
    {
        Label++;
    }
    UINT IconId = 0;
    if (Label[0] == MenuIconMarker)
    {
        int Index = (int)(Label[1] - MenuIconValueBase);
        if (Index >= 0 && Index < MenuIconCount)
        {
            IconId = MenuIconIds[Index];
        }
        Label += 2;
    }
    if (Label[0] == MenuSeparatorMarker)
    {
        MeasureItem->itemWidth = 8;
        MeasureItem->itemHeight = (UINT)(8 * DPIScale(m_hMainWindow));
        return;
    }

    std::wstring Text;
    std::wstring Shortcut;
    SplitMenuLabel(Label, Text, Shortcut);
    HDC hdc = GetDC(m_hMainWindow);
    if (hdc != nullptr)
    {
        HFONT Font = CreateThemeFont(13, FW_NORMAL);
        HFONT OldFont = (HFONT)SelectObject(hdc, Font);
        RECT TextRect = {0, 0, 0, 0};
        DrawTextW(hdc, Text.c_str(), -1, &TextRect, DT_CALCRECT | DT_SINGLELINE);
        int ShortcutWidth = 0;
        if (!Shortcut.empty())
        {
            SIZE ShortcutSize = {0, 0};
            GetTextExtentPoint32W(hdc, Shortcut.c_str(), (int)Shortcut.length(), &ShortcutSize);
            ShortcutWidth = ShortcutSize.cx;
        }
        SelectObject(hdc, OldFont);
        DeleteObject(Font);
        ReleaseDC(m_hMainWindow, hdc);
        int Extra = (int)((IconId != 0 ? 68 : 32) * DPIScale(m_hMainWindow) + 0.5f);
        if (ShortcutWidth > 0)
        {
            Extra += ShortcutWidth + (int)(24 * DPIScale(m_hMainWindow) + 0.5f);
        }
        MeasureItem->itemWidth = (UINT)(TextRect.right - TextRect.left + Extra);
    }
    MeasureItem->itemHeight = (UINT)(30 * DPIScale(m_hMainWindow));
}

bool CMainGui::DrawMenuItem(const DRAWITEMSTRUCT * DrawItem)
{
    if (DrawItem == nullptr || DrawItem->itemData == 0)
    {
        return false;
    }

    wchar_t * Label = (wchar_t *)DrawItem->itemData;
    bool Submenu = false;
    if (Label[0] == MenuSubmenuMarker)
    {
        Submenu = true;
        Label++;
    }
    UINT IconId = 0;
    if (Label[0] == MenuIconMarker)
    {
        int Index = (int)(Label[1] - MenuIconValueBase);
        if (Index >= 0 && Index < MenuIconCount)
        {
            IconId = MenuIconIds[Index];
        }
        Label += 2;
    }
    HDC hdc = DrawItem->hDC;
    RECT Rect = DrawItem->rcItem;

    if (Label[0] == MenuSeparatorMarker)
    {
        // Ownerdraw items are not erased by the menu window here; without this
        // fill the separator row keeps the (black) background behind the popup
        // while the normal items paint the menu surface themselves.
        HBRUSH Background = CreateSolidBrush(ThemeMenuSurface);
        FillRect(hdc, &Rect, Background);
        DeleteObject(Background);

        int LineY = (Rect.top + Rect.bottom) / 2;
        HPEN Pen = CreatePen(PS_SOLID, 1, ThemeBorder);
        HPEN OldPen = (HPEN)SelectObject(hdc, Pen);
        MoveToEx(hdc, Rect.left + 4, LineY, nullptr);
        LineTo(hdc, Rect.right - 4, LineY);
        SelectObject(hdc, OldPen);
        DeleteObject(Pen);
        return true;
    }

    bool Selected = (DrawItem->itemState & (ODS_SELECTED | ODS_HOTLIGHT)) != 0;
    bool Disabled = (DrawItem->itemState & ODS_DISABLED) != 0;

    HBRUSH Background = CreateSolidBrush(Selected ? ThemeSelection : ThemeMenuSurface);
    FillRect(hdc, &Rect, Background);
    DeleteObject(Background);

    if (Selected)
    {
        // DrawEdge uses the system 3D highlight color (white) in light themes.
        HBRUSH Border = CreateSolidBrush(ThemeAccent);
        FrameRect(hdc, &Rect, Border);
        DeleteObject(Border);
    }

    float Scale = DPIScale(m_hMainWindow);
    HFONT Font = CreateThemeFont(13, FW_NORMAL);
    HFONT OldFont = (HFONT)SelectObject(hdc, Font);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, Disabled ? ThemeMuted : (Selected ? ThemeAccent : ThemeText));

    const bool Checked = (DrawItem->itemState & ODS_CHECKED) != 0;
    if (IconId != 0)
    {
        int IconSize = (int)(20 * Scale + 0.5f);
        int IconLeft = Rect.left + (int)(12 * Scale + 0.5f);
        int IconTop = Rect.top + (Rect.bottom - Rect.top - IconSize) / 2;
        if (Checked)
        {
            // A checked item draws the tick in the icon slot. Reserving a
            // separate check column would push every item away from the edge.
            RECT CheckRect = {IconLeft, Rect.top, IconLeft + IconSize, Rect.bottom};
            DrawTextW(hdc, L"\x2713", -1, &CheckRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        else
        {
            HICON Icon = (HICON)LoadImage(GetModuleHandle(nullptr), MAKEINTRESOURCE(IconId), IMAGE_ICON, IconSize, IconSize, LR_DEFAULTCOLOR);
            if (Icon != nullptr)
            {
                if (Disabled)
                {
                    DrawTintedIcon(hdc, Icon, IconLeft, IconTop, IconSize, ThemeMuted);
                }
                else
                {
                    DrawIconEx(hdc, IconLeft, IconTop, Icon, IconSize, IconSize, 0, nullptr, DI_NORMAL);
                }
                DestroyIcon(Icon);
            }
        }
    }

    int TextLeft = Rect.left + (IconId != 0 ? (int)(40 * Scale + 0.5f) : 10);
    if (Checked && IconId == 0)
    {
        RECT CheckRect = {Rect.left + 2, Rect.top, Rect.left + 18, Rect.bottom};
        DrawTextW(hdc, L"\x2713", -1, &CheckRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        TextLeft += 12;
    }

    std::wstring Text;
    std::wstring Shortcut;
    SplitMenuLabel(Label, Text, Shortcut);
    int ArrowWidth = GetSystemMetrics(SM_CXMENUCHECK);
    if (ArrowWidth <= 0)
    {
        ArrowWidth = (int)(16 * Scale + 0.5f);
    }

    int TextRight = Rect.right - ArrowWidth;
    if (!Shortcut.empty())
    {
        SIZE ShortcutSize = {0, 0};
        GetTextExtentPoint32W(hdc, Shortcut.c_str(), (int)Shortcut.length(), &ShortcutSize);
        RECT ShortcutRect = {TextRight - ShortcutSize.cx - (int)(8 * Scale + 0.5f), Rect.top,
                             TextRight - (int)(8 * Scale + 0.5f), Rect.bottom};
        DrawTextW(hdc, Shortcut.c_str(), -1, &ShortcutRect,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        TextRight = ShortcutRect.left - (int)(12 * Scale + 0.5f);
    }

    RECT TextRect = {TextLeft, Rect.top, TextRight, Rect.bottom};
    DrawTextW(hdc, Text.c_str(), -1, &TextRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    if (Submenu)
    {
        int IconSize = (int)(16 * Scale + 0.5f);
        int IconLeft = Rect.right - ArrowWidth + (ArrowWidth - IconSize) / 2;
        int IconTop = Rect.top + (Rect.bottom - Rect.top - IconSize) / 2;
        UINT ArrowIcon = Selected && !Disabled ? IDI_SubmenuAccent : IDI_SubmenuBorder;
        HICON Icon = (HICON)LoadImage(GetModuleHandle(nullptr), MAKEINTRESOURCE(ArrowIcon), IMAGE_ICON,
                                      IconSize, IconSize, LR_DEFAULTCOLOR);
        if (Icon != nullptr)
        {
            DrawIconEx(hdc, IconLeft, IconTop, Icon, IconSize, IconSize, 0, nullptr, DI_NORMAL);
            DestroyIcon(Icon);
        }

        // Windows draws the submenu arrow itself after WM_DRAWITEM, using the
        // system menu colors. Exclude the item so that only our arrow remains.
        ExcludeClipRect(hdc, Rect.left, Rect.top, Rect.right, Rect.bottom);
    }

    SelectObject(hdc, OldFont);
    DeleteObject(Font);
    return true;
}

void CMainGui::PaintCustomMenuBar(HWND hWnd, HDC hdc)
{
    if (hdc == nullptr)
    {
        return;
    }

    RECT Client;
    GetClientRect(hWnd, &Client);
    int Height = CustomMenuHeight(hWnd);

    HBRUSH Background = CreateSolidBrush(ThemeMenuSurface);
    FillRectCoords(hdc, 0, 0, Client.right, Height, Background);
    DeleteObject(Background);

    HBRUSH Border = CreateSolidBrush(ThemeBorder);
    FillRectCoords(hdc, 0, Height - 1, Client.right, Height, Border);
    DeleteObject(Border);

    float Scale = DPIScale(hWnd);
    std::vector<CUSTOM_MENU_ITEM> Items = BuildCustomMenuItems(hWnd, m_hMenu);
    HFONT Font = CreateThemeFont(13, FW_NORMAL);
    HFONT OldFont = (HFONT)SelectObject(hdc, Font);
    SetBkMode(hdc, TRANSPARENT);

    for (size_t i = 0; i < Items.size(); i++)
    {
        const CUSTOM_MENU_ITEM & Item = Items[i];
        bool Hot = (int)i == m_HotMenuItem && Item.Enabled;
        if (Hot)
        {
            HBRUSH Highlight = CreateSolidBrush(ThemeSelection);
            FillRect(hdc, &Item.Rect, Highlight);
            DeleteObject(Highlight);
            HBRUSH AccentBorder = CreateSolidBrush(ThemeAccent);
            FrameRect(hdc, &Item.Rect, AccentBorder);
            DeleteObject(AccentBorder);
        }

        if (Item.IconId != 0)
        {
            int IconSize = (int)(24 * Scale + 0.5f);
            int IconLeft = Item.Rect.left + (int)(12 * Scale + 0.5f);
            int IconTop = Item.Rect.top + (Item.Rect.bottom - Item.Rect.top - IconSize) / 2;
            HICON Icon = (HICON)LoadImage(GetModuleHandle(nullptr), MAKEINTRESOURCE(Item.IconId), IMAGE_ICON,
                                          IconSize, IconSize, LR_DEFAULTCOLOR);
            if (Icon != nullptr)
            {
                if (Item.Enabled)
                {
                    DrawIconEx(hdc, IconLeft, IconTop, Icon, IconSize, IconSize, 0, nullptr, DI_NORMAL);
                }
                else
                {
                    DrawTintedIcon(hdc, Icon, IconLeft, IconTop, IconSize, ThemeMuted);
                }
                DestroyIcon(Icon);
            }
        }

        SetTextColor(hdc, !Item.Enabled ? ThemeMuted : (Hot ? ThemeAccent : ThemeText));
        int TextLeft = Item.Rect.left + (Item.IconId != 0 ? (int)(44 * Scale + 0.5f) : 10);
        RECT TextRect = {TextLeft, Item.Rect.top, Item.Rect.right - 4, Item.Rect.bottom};
        DrawTextW(hdc, Item.Label.c_str(), -1, &TextRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    SelectObject(hdc, OldFont);
    DeleteObject(Font);
}

bool CMainGui::CustomMenuHitTest(HWND hWnd, const POINT & Cursor, int & Index)
{
    Index = -1;
    if (Cursor.y < 0 || Cursor.y >= CustomMenuHeight(hWnd))
    {
        return false;
    }

    std::vector<CUSTOM_MENU_ITEM> Items = BuildCustomMenuItems(hWnd, m_hMenu);
    for (size_t i = 0; i < Items.size(); i++)
    {
        if (Cursor.x >= Items[i].Rect.left && Cursor.x < Items[i].Rect.right)
        {
            Index = (int)i;
            return true;
        }
    }
    return false;
}

void CMainGui::ShowTopLevelMenu(HWND hWnd, int Index)
{
    while (m_hMenu != nullptr && Index >= 0)
    {
        MENUITEMINFOW Info;
        memset(&Info, 0, sizeof(Info));
        Info.cbSize = sizeof(Info);
        Info.fMask = MIIM_STATE | MIIM_SUBMENU;
        if (!GetMenuItemInfoW(m_hMenu, Index, TRUE, &Info) || Info.hSubMenu == nullptr ||
            (Info.fState & (MFS_DISABLED | MFS_GRAYED)) != 0)
        {
            return;
        }

        std::vector<CUSTOM_MENU_ITEM> Items = BuildCustomMenuItems(hWnd, m_hMenu);
        if ((size_t)Index >= Items.size())
        {
            return;
        }

        POINT Screen = {Items[Index].Rect.left, CustomMenuHeight(hWnd)};
        ClientToScreen(hWnd, &Screen);

        m_HotMenuItem = Index;
        HDC hdc = GetDC(hWnd);
        PaintCustomMenuBar(hWnd, hdc);
        if (hdc != nullptr)
        {
            ReleaseDC(hWnd, hdc);
        }

        // TrackPopupMenu runs its own modal loop. A timer watches the cursor so
        // moving over another top-level item switches menus like a native bar.
        g_PendingMenuBarIndex = -1;
        g_OpenMenuBarIndex = Index;
        SetTimer(hWnd, MenuBarHoverTimer, 40, nullptr);
        UINT Command = TrackPopupMenu(Info.hSubMenu, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RETURNCMD,
                                      Screen.x, Screen.y, 0, hWnd, nullptr);
        KillTimer(hWnd, MenuBarHoverTimer);
        g_OpenMenuBarIndex = -1;

        m_HotMenuItem = -1;
        hdc = GetDC(hWnd);
        PaintCustomMenuBar(hWnd, hdc);
        if (hdc != nullptr)
        {
            ReleaseDC(hWnd, hdc);
        }

        if (Command != 0)
        {
            PostMessageW(m_hMainWindow, WM_COMMAND, MAKEWPARAM(Command, 0), 0);
            return;
        }

        // The timer asked to switch to another top-level item; reopen it.
        Index = g_PendingMenuBarIndex;
        g_PendingMenuBarIndex = -1;
    }
}

void CMainGui::ApplyWindowTheme(void)
{
    static bool Applying = false;
    if (Applying || !IsWindow(m_hMainWindow))
    {
        return;
    }
    Applying = true;

    if (!ApplyDwmTheme(m_hMainWindow))
    {
        PaintWindowFrame(m_hMainWindow);
    }

    if (IsWindow(m_hStatusWnd))
    {
        SendMessage(m_hStatusWnd, SB_SETBKCOLOR, 0, (LPARAM)ThemeMenuSurface);
    }

    Applying = false;
}

void CMainGui::SetStatusText(int Panel, const wchar_t * Text)
{
    static wchar_t Message[2][500];
    if (Panel >= 2)
    {
        g_Notify->BreakPoint(__FILE__, __LINE__);
        return;
    }
    wchar_t * Msg = Message[Panel];

    memset(Msg, 0, sizeof(Message[0]));
    _snwprintf(Msg, sizeof(Message[0]) / sizeof(Message[0][0]), L"%s", Text);
    Msg[(sizeof(Message[0]) / sizeof(Message[0][0])) - 1] = 0;
    if (GetCurrentThreadId() == m_ThreadId)
    {
        SendMessage(m_hStatusWnd, SB_SETTEXT, Panel, (LPARAM)Msg);
    }
    else
    {
        PostMessage(m_hStatusWnd, SB_SETTEXT, Panel, (LPARAM)Msg);
    }
}

void CMainGui::ShowStatusBar(bool ShowBar)
{
    ShowWindow(m_hStatusWnd, ShowBar ? SW_SHOW : SW_HIDE);
}

void CMainGui::RebuildCoverCache(void)
{
    if (m_PJ64Plus != nullptr)
    {
        m_PJ64Plus->RebuildCoverCache();
    }
}

void CMainGui::SaveWindowLoc(void)
{
    bool flush = false;
    if (m_SaveMainWindowPos)
    {
        m_SaveMainWindowPos = false;
        UISettingsSaveDword(UserInterface_MainWindowTop, m_SaveMainWindowTop);
        UISettingsSaveDword(UserInterface_MainWindowLeft, m_SaveMainWindowLeft);
        flush = true;
    }

    if (flush)
    {
        CSettingTypeApplication::Flush();
    }
}

LRESULT CALLBACK CMainGui::MainGui_Proc(HWND hWnd, DWORD uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_CREATE:
    {
        // Record class for future usage
        LPCREATESTRUCT lpcs = (LPCREATESTRUCT)lParam;
        CMainGui * _this = (CMainGui *)lpcs->lpCreateParams;
        SetProp(hWnd, L"Class", _this);

        _this->m_hMainWindow = hWnd;
        _this->m_hMenuBarWnd = CreateWindowExW(0, L"PJ64PlusMenuBar", L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                                               0, 0, 0, 0, hWnd, nullptr, GetModuleHandle(nullptr), _this);
        _this->CreateStatusBar();
        _this->ApplyWindowTheme();

        _this->m_PJ64Plus = new CPJ64Plus(*_this, hWnd);
        _this->m_PJ64Plus->Create();
        _this->UpdateShellVisibility();

        // Move the main window to the location last executed from or center the window
        int X = (GetSystemMetrics(SM_CXSCREEN) - _this->Width()) / 2;
        int Y = (GetSystemMetrics(SM_CYSCREEN) - _this->Height()) / 2;

        UISettingsLoadDword(UserInterface_MainWindowTop, (uint32_t &)Y);
        UISettingsLoadDword(UserInterface_MainWindowLeft, (uint32_t &)X);

        _this->SetPos(X, Y);

        _this->ChangeWinSize(long(ShellDefaultClientWidth * _this->DPIScale(hWnd)),
                             long(ShellDefaultClientHeight * _this->DPIScale(hWnd)));
    }
    break;
    case WM_NCACTIVATE:
    case WM_NCPAINT:
    case WM_THEMECHANGED:
    {
        LRESULT Result = DefWindowProc(hWnd, uMsg, wParam, lParam);
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
        if (_this != nullptr)
        {
            _this->ApplyWindowTheme();
        }
        return Result;
    }
    case WM_SYSCOMMAND:
        switch (wParam)
        {
        case SC_SCREENSAVE:
        case SC_MONITORPOWER:
        {
            CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
            if (_this && _this->bCPURunning() && !g_Settings->LoadBool(GameRunning_CPU_Paused) && UISettingsLoadBool(Setting_DisableScrSaver))
            {
                return 0;
            }
        }
        break;
        }
        return DefWindowProc(hWnd, uMsg, wParam, lParam);
        break;
    case WM_MOVE:
    {
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");

        if (!_this->m_bMainWindow || !_this->m_Created || _this->m_AttachingMenu || _this->m_MakingVisible || IsIconic(hWnd) || IsZoomed(hWnd))
        {
            break;
        }

        // Get the current position of the window
        RECT WinRect;
        GetWindowRect(hWnd, &WinRect);

        // Save the location of the window
        _this->m_SaveMainWindowPos = true;
        _this->m_SaveMainWindowTop = WinRect.top;
        _this->m_SaveMainWindowLeft = WinRect.left;
        KillTimer(hWnd, Timer_SetWindowPos);
        SetTimer(hWnd, Timer_SetWindowPos, 1000, nullptr);
    }
        if (CGuiSettings::bCPURunning() && g_BaseSystem)
        {
            if (g_Plugins->Gfx() && g_Plugins->Gfx()->MoveScreen)
            {
                WriteTrace(TraceVideoPlugin, TraceDebug, "Starting");
                g_Plugins->Gfx()->MoveScreen((int)(short)LOWORD(lParam), (int)(short)HIWORD(lParam));
                WriteTrace(TraceVideoPlugin, TraceDebug, "Done");
            }
        }
        break;
    case WM_TIMER:
        if (wParam == Timer_SetWindowPos)
        {
            KillTimer(hWnd, Timer_SetWindowPos);
            CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
            _this->SaveWindowLoc();
            break;
        }
        if (wParam == Timer_RestoreShellSize)
        {
            KillTimer(hWnd, Timer_RestoreShellSize);
            CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
            if (_this != nullptr && !g_Settings->LoadBool(GameRunning_CPU_Running) &&
                !g_Settings->LoadBool(GameRunning_LoadingInProgress))
            {
                // Final pass: the GFX plugin may have resized the window during
                // its own shutdown, after the first WM_GAME_CLOSED restore.
                _this->RestoreShellWindowSize();
                _this->m_ShellRestorePending = false;
            }
            break;
        }
        break;
    case WM_SIZE:
    {
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
        if (_this)
        {
            _this->Resize(wParam, LOWORD(lParam), HIWORD(lParam));
            // Remember how the shell looked before a game took over the window.
            // Once a restore is pending, the plugin-driven sizes must not
            // overwrite this state.
            if (!_this->m_ShellRestorePending && !g_Settings->LoadBool(GameRunning_CPU_Running) &&
                !g_Settings->LoadBool(GameRunning_LoadingInProgress))
            {
                _this->CaptureShellWindowState();
            }
        }
    }
    break;
    case WM_MEASUREITEM:
    {
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
        if (_this)
        {
            _this->MeasureMenuItem((MEASUREITEMSTRUCT *)lParam);
        }
    }
    break;
    case WM_DRAWITEM:
    {
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
        if (_this && _this->DrawMenuItem((DRAWITEMSTRUCT *)lParam))
        {
            break;
        }
        return DefWindowProc(hWnd, uMsg, wParam, lParam);
    }
    break;
    case WM_ERASEBKGND:
    {
        // Never let the stock window background (white in light themes) show
        // through gaps around the shell, menu and status bar.
        HDC EraseDC = (HDC)wParam;
        if (EraseDC != nullptr)
        {
            RECT ClientRect;
            GetClientRect(hWnd, &ClientRect);
            HBRUSH Background = CreateSolidBrush(ThemeBackground);
            FillRect(EraseDC, &ClientRect, Background);
            DeleteObject(Background);
        }
        return 1;
    }
    case WM_PAINT:
    {
        ValidateRect(hWnd, nullptr);
    }
    break;
    case WM_KEYUP:
    {
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");

        if (_this->m_bMainWindow && bCPURunning())
        {
            if (g_BaseSystem)
            {
                if (g_Plugins && g_Plugins->Control()->WM_KeyUp)
                {
                    g_Plugins->Control()->WM_KeyUp((uint32_t)((UINT_PTR)wParam), (uint32_t)((UINT_PTR)lParam));
                }
            }
        }
    }
    break;
    case WM_KEYDOWN:
    {
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");

        if (_this->m_bMainWindow && bCPURunning())
        {
            if (g_BaseSystem)
            {
                if (g_Plugins && g_Plugins->Control()->WM_KeyDown)
                {
                    g_Plugins->Control()->WM_KeyDown((uint32_t)((UINT_PTR)wParam), (uint32_t)((UINT_PTR)lParam));
                }
            }
        }
    }
    break;
    case WM_SETFOCUS:
    {
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
        if (_this->m_bMainWindow && bCPURunning() && bAutoSleep())
        {
            if (g_BaseSystem)
            {
                g_BaseSystem->ExternalEvent(SysEvent_ResumeCPU_AppGainedFocus);
            }
        }
    }
    break;
    case WM_KILLFOCUS:
    {
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
        if (_this->m_bMainWindow && bCPURunning())
        {
            if (g_BaseSystem)
            {
                if (bAutoSleep())
                {
                    g_BaseSystem->ExternalEvent(SysEvent_PauseCPU_AppLostFocus);
                }

                if (g_Plugins && g_Plugins->Control()->WM_KillFocus)
                {
                    g_Plugins->Control()->WM_KillFocus((uint32_t)((UINT_PTR)wParam), (uint32_t)((UINT_PTR)lParam));
                }
            }
        }
    }
    break;
    case WM_ACTIVATEAPP:
    {
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
        DWORD fActive = (BOOL)wParam;

        if (_this->m_bMainWindow && bCPURunning())
        {
            if (!fActive && UISettingsLoadBool(UserInterface_InFullScreen) && UISettingsLoadBool(UserInterface_ExitFullscreenOnLoseFocus))
            {
                Notify().WindowMode();
                if (bAutoSleep() && g_BaseSystem)
                {
                    //System->ExternalEvent(PauseCPU_AppLostActiveDelayed );
                }
                break;
            }
            if (bAutoSleep() || fActive)
            {
                if (g_BaseSystem)
                {
                    g_BaseSystem->ExternalEvent(fActive ? SysEvent_ResumeCPU_AppGainedActive : SysEvent_PauseCPU_AppLostActive);
                }
            }
        }
    }
    break;
    case WM_HIDE_CUROSR:
        if (!wParam)
        {
            while (ShowCursor(FALSE) >= 0)
            {
                Sleep(0);
            }
        }
        else
        {
            while (ShowCursor(TRUE) < 0)
            {
                Sleep(0);
            }
        }
        break;
    case WM_MAKE_FOCUS:
    {
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
        _this->BringToTop();
    }
    break;
    case WM_RESET_PLUGIN:
    {
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
        if (_this->m_ResetInfo != nullptr)
        {
            g_Notify->BreakPoint(__FILE__, __LINE__);
        }
        _this->m_ResetInfo = (RESET_PLUGIN *)lParam;
        _this->m_ResetPlugins = true;
    }
    break;
    case WM_SHELL_REFRESH:
    {
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
        if (_this != nullptr && _this->m_PJ64Plus != nullptr)
        {
            _this->m_PJ64Plus->Refresh();
        }
    }
    break;
    case WM_GAME_CLOSED:
    {
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
        Notify().WindowMode();
        if (_this != nullptr)
        {
            _this->RestoreShellWindowSize();
            // The GFX plugin finishes RomClosed after this message is pumped
            // during CloseCpu(); verify the shell size once everything settled.
            KillTimer(hWnd, Timer_RestoreShellSize);
            SetTimer(hWnd, Timer_RestoreShellSize, 750, nullptr);
            _this->UpdateShellVisibility();
            _this->RefreshMenu();
            _this->SetWindowCaption(nullptr);
            _this->MakeWindowOnTop(false);
            _this->SetStatusText(0, L"");
            _this->SetStatusText(1, L"");
        }
    }
    break;
    case WM_JSAPI_ACTION:
    {
        switch (wParam)
        {
        case JSAPI_ACT_OPEN_ROM:
        {
            char * romPath = (char *)lParam;
            stdstr ext = CPath(romPath).GetExtension();
            if ((_stricmp(ext.c_str(), "ndd") != 0) && (_stricmp(ext.c_str(), "d64") != 0))
            {
                g_BaseSystem->RunFileImage(romPath);
            }
            else
            {
                g_BaseSystem->RunDiskImage(romPath);
            }
            delete[] romPath;
        }
        break;
        case JSAPI_ACT_CLOSE_ROM:
            if (g_BaseSystem)
            {
                g_BaseSystem->ExternalEvent(SysEvent_CloseCPU);
            }
            break;
        case JSAPI_ACT_RESET:
            if (g_BaseSystem)
            {
                g_BaseSystem->ExternalEvent(lParam != 0 ? SysEvent_ResetCPU_Soft : SysEvent_ResetCPU_Hard);
            }
            break;
        case JSAPI_ACT_PAUSE:
            g_BaseSystem->ExternalEvent(SysEvent_PauseCPU_FromMenu);
            break;
        case JSAPI_ACT_RESUME:
            g_BaseSystem->ExternalEvent(SysEvent_ResumeCPU_FromMenu);
            break;
        }
    }
    break;
    case WM_LBUTTONDOWN:
    case WM_MBUTTONDOWN:
    case WM_RBUTTONDOWN:
        if (g_DebugSettings.haveDebugger)
        {
            SetCapture(hWnd);
            CDebuggerUI * debugger = (CDebuggerUI *)g_Debugger;
            debugger->ScriptSystem()->DoMouseEvent(JS_HOOK_MOUSEDOWN,
                                                   GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), uMsg);
        }
        break;
    case WM_LBUTTONUP:
    case WM_MBUTTONUP:
    case WM_RBUTTONUP:
        if (g_DebugSettings.haveDebugger)
        {
            ReleaseCapture();
            CDebuggerUI * debugger = (CDebuggerUI *)g_Debugger;
            debugger->ScriptSystem()->DoMouseEvent(JS_HOOK_MOUSEUP,
                                                   GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), uMsg);
        }
        break;
    case WM_MOUSEMOVE:
        if (g_DebugSettings.haveDebugger)
        {
            static int lastX = 0;
            static int lastY = 0;
            int x = GET_X_LPARAM(lParam);
            int y = GET_Y_LPARAM(lParam);
            if (lastX != x || lastY != y)
            {
                CDebuggerUI * debugger = (CDebuggerUI *)g_Debugger;
                debugger->ScriptSystem()->DoMouseEvent(JS_HOOK_MOUSEMOVE, x, y, (DWORD)-1);
                lastX = x;
                lastY = y;
            }
        }
        break;
    case WM_INITMENUPOPUP:
        ThemePopupMenuWindow((HMENU)wParam);
        break;
    case WM_COMMAND:
    {
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
        if (_this == nullptr)
        {
            break;
        }

        switch (LOWORD(wParam))
        {
        case ID_POPUPMENU_PLAYGAME:
        {
            const std::string Rom = _this->m_PJ64Plus != nullptr ? _this->m_PJ64Plus->SelectedRomPath() : std::string();
            if (Rom.empty() || g_BaseSystem == nullptr)
            {
                break;
            }
            if (IsDiskRomPath(Rom))
            {
                g_BaseSystem->RunDiskImage(Rom.c_str());
            }
            else
            {
                g_BaseSystem->RunFileImage(Rom.c_str());
            }
        }
        break;
        case ID_POPUPMENU_PLAYGAMEWITHDISK:
        {
            const std::string Rom = _this->m_PJ64Plus != nullptr ? _this->m_PJ64Plus->SelectedRomPath() : std::string();
            if (Rom.empty() || g_BaseSystem == nullptr)
            {
                break;
            }
            CPath FileName;
            const char * Filter = "N64DD Disk Image (*.ndd, *.d64)\0*.ndd;*.d64\0All files (*.*)\0*.*\0";
            if (FileName.SelectFile(hWnd, g_Settings->LoadStringVal(RomList_GameDir).c_str(), Filter, true))
            {
                g_BaseSystem->RunDiskComboImage(Rom.c_str(), FileName);
            }
        }
        break;
        case ID_POPUPMENU_ROMDIRECTORY: _this->SelectRomDir(); break;
        case ID_POPUPMENU_REFRESHROMLIST: _this->RefreshRomList(); break;
        case ID_POPUPMENU_ROMINFORMATION:
        {
            const std::string Rom = _this->m_PJ64Plus != nullptr ? _this->m_PJ64Plus->SelectedRomPath() : std::string();
            if (!Rom.empty())
            {
                RomInformation Info(Rom.c_str());
                Info.DisplayInformation(hWnd);
            }
        }
        break;
        case ID_POPUPMENU_EDITSETTINGS:
        case ID_POPUPMENU_EDITCHEATS:
        case ID_POPUPMENU_CHOOSEENHANCEMENT:
        {
            const std::string Rom = _this->m_PJ64Plus != nullptr ? _this->m_PJ64Plus->SelectedRomPath() : std::string();
            if (Rom.empty())
            {
                break;
            }

            if (!IsDiskRomPath(Rom))
            {
                CN64Rom N64Rom;
                if (!N64Rom.LoadN64Image(Rom.c_str(), true))
                {
                    break;
                }
                N64Rom.SaveRomSettingID(true);

                if (LOWORD(wParam) == ID_POPUPMENU_EDITSETTINGS)
                {
                    CSettingConfig SettingConfig(true);
                    SettingConfig.Display(hWnd);
                }
                else if (LOWORD(wParam) == ID_POPUPMENU_EDITCHEATS)
                {
                    g_Enhancements->ResetActive(nullptr);
                    g_Enhancements->LoadActive(nullptr, nullptr);
                    _this->m_CheatsUI.Display(hWnd, true);
                }
                else if (LOWORD(wParam) == ID_POPUPMENU_CHOOSEENHANCEMENT)
                {
                    g_Enhancements->LoadActive(nullptr, nullptr);
                    _this->m_EnhancementUI.Display(hWnd, true);
                }

                if (g_Rom)
                {
                    g_Rom->SaveRomSettingID(false);
                }
                else
                {
                    N64Rom.ClearRomSettingID();
                }
            }
            else
            {
                CN64Disk Disk;
                Disk.LoadDiskImage(Rom.c_str());
                Disk.SaveDiskSettingID(true);

                if (LOWORD(wParam) == ID_POPUPMENU_EDITSETTINGS)
                {
                    CSettingConfig SettingConfig(true);
                    SettingConfig.Display(hWnd);
                }
                else if (LOWORD(wParam) == ID_POPUPMENU_EDITCHEATS)
                {
                    CCheatsUI().Display(hWnd, true);
                }

                if (g_Disk)
                {
                    g_Disk->SaveDiskSettingID(false);
                }
                else
                {
                    Disk.ClearDiskSettingID();
                }
            }
        }
        break;
        default:
            if (_this->m_Menu)
            {
                if (LOWORD(wParam) > 5000 && LOWORD(wParam) <= 5100)
                {
                    if (g_Plugins->RSP())
                    {
                        g_Plugins->RSP()->ProcessMenuItem(LOWORD(wParam));
                    }
                }
                else if (LOWORD(wParam) > 5200 && LOWORD(wParam) <= 5300)
                {
                    if (g_Plugins->Gfx() && g_Plugins->Gfx()->OnRomBrowserMenuItem != nullptr)
                    {
                        const std::string Rom = _this->m_PJ64Plus != nullptr ? _this->m_PJ64Plus->SelectedRomPath() : std::string();
                        CN64Rom N64Rom;
                        if (Rom.empty() || !N64Rom.LoadN64Image(Rom.c_str(), true))
                        {
                            break;
                        }
                        N64Rom.SaveRomSettingID(true);
                        g_Notify->DisplayMessage(0, EMPTY_STRING);
                        g_Plugins->Gfx()->OnRomBrowserMenuItem(LOWORD(wParam), hWnd, N64Rom.GetRomAddress());
                        if (g_Rom)
                        {
                            g_Rom->SaveRomSettingID(false);
                        }
                        else
                        {
                            g_Settings->SaveString(Game_IniKey, "");
                        }
                    }
                }
                else if (_this->m_Menu->ProcessMessage(hWnd, HIWORD(wParam), LOWORD(wParam)))
                {
                    return true;
                }
            }
        }
    }
    break;
    case WM_DROPFILES:
    {
        char filename[MAX_PATH];

        HDROP hDrop = (HDROP)wParam;
        DragQueryFileA(hDrop, 0, filename, sizeof(filename));
        DragFinish(hDrop);

        stdstr ext = CPath(filename).GetExtension();
        if ((!(_stricmp(ext.c_str(), "ndd") == 0)) && (!(_stricmp(ext.c_str(), "d64") == 0)))
        {
            CN64System::RunFileImage(filename);
        }
        else
        {
            CN64System::RunDiskImage(filename);
        }
    }
    break;
    case WM_DESTROY:
        WriteTrace(TraceUserInterface, TraceDebug, "WM_DESTROY - start");
        {
            CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
            if (_this->m_bMainWindow)
            {
                Notify().WindowMode();
            }
            _this->m_hMainWindow = nullptr;
            WriteTrace(TraceUserInterface, TraceDebug, "WM_DESTROY - 1");
            if (_this->m_bMainWindow)
            {
                WriteTrace(TraceUserInterface, TraceDebug, "WM_DESTROY - 2");
                _this->SaveWindowLoc();
            }
        }
        WriteTrace(TraceUserInterface, TraceDebug, "WM_DESTROY - 3");
        RemoveProp(hWnd, L"Class");
        WriteTrace(TraceUserInterface, TraceDebug, "WM_DESTROY - 4");
        PostQuitMessage(0);
        WriteTrace(TraceUserInterface, TraceDebug, "WM_DESTROY - Done");
        break;
    default:
        return DefWindowProc(hWnd, uMsg, wParam, lParam);
    }
    return TRUE;
}

LRESULT CALLBACK CMainGui::MenuBar_Proc(HWND hWnd, DWORD uMsg, WPARAM wParam, LPARAM lParam)
{
    static bool Tracking = false;
    switch (uMsg)
    {
    case WM_CREATE:
    {
        LPCREATESTRUCT Create = (LPCREATESTRUCT)lParam;
        SetProp(hWnd, L"Class", Create->lpCreateParams);
        return 0;
    }
    case WM_INITMENUPOPUP:
        ThemePopupMenuWindow((HMENU)wParam);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
    {
        PAINTSTRUCT Paint;
        HDC hdc = BeginPaint(hWnd, &Paint);
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
        if (_this != nullptr && hdc != nullptr)
        {
            _this->PaintCustomMenuBar(hWnd, hdc);
        }
        if (hdc != nullptr)
        {
            EndPaint(hWnd, &Paint);
        }
        return 0;
    }
    case WM_LBUTTONDOWN:
    {
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
        if (_this != nullptr)
        {
            POINT Cursor = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            int Index = -1;
            if (_this->CustomMenuHitTest(hWnd, Cursor, Index))
            {
                _this->ShowTopLevelMenu(hWnd, Index);
                return 0;
            }
        }
        break;
    }
    case WM_MOUSEMOVE:
    {
        if (!Tracking)
        {
            TRACKMOUSEEVENT Track;
            memset(&Track, 0, sizeof(Track));
            Track.cbSize = sizeof(Track);
            Track.dwFlags = TME_LEAVE;
            Track.hwndTrack = hWnd;
            if (TrackMouseEvent(&Track))
            {
                Tracking = true;
            }
        }

        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
        if (_this != nullptr)
        {
            POINT Cursor = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            int Index = -1;
            int Hot = _this->CustomMenuHitTest(hWnd, Cursor, Index) ? Index : -1;
            if (Hot != _this->m_HotMenuItem)
            {
                _this->m_HotMenuItem = Hot;
                InvalidateRect(hWnd, nullptr, FALSE);
            }
            if (g_OpenMenuBarIndex >= 0 && Hot >= 0 && Hot != g_OpenMenuBarIndex)
            {
                // The menu bar still receives mouse moves while a popup is open;
                // switch immediately instead of waiting for the hover timer.
                g_PendingMenuBarIndex = Hot;
                EndMenu();
            }
        }
        return 0;
    }
    case WM_MOUSELEAVE:
    {
        Tracking = false;
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
        if (_this != nullptr)
        {
            // Keep the open top-level item highlighted while its popup owns
            // the mouse; otherwise the hover color disappears as soon as the
            // dropdown appears.
            const int Hot = g_OpenMenuBarIndex >= 0 ? g_OpenMenuBarIndex : -1;
            if (_this->m_HotMenuItem != Hot)
            {
                _this->m_HotMenuItem = Hot;
                InvalidateRect(hWnd, nullptr, FALSE);
            }
        }
        return 0;
    }
    case WM_TIMER:
    {
        if (wParam != MenuBarHoverTimer)
        {
            break;
        }
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
        if (_this == nullptr || g_OpenMenuBarIndex < 0)
        {
            return 0;
        }

        POINT Cursor;
        if (!GetCursorPos(&Cursor))
        {
            return 0;
        }
        RECT BarRect;
        if (!GetWindowRect(hWnd, &BarRect) || !PtInRect(&BarRect, Cursor))
        {
            return 0;
        }
        ScreenToClient(hWnd, &Cursor);

        int Index = -1;
        if (!_this->CustomMenuHitTest(hWnd, Cursor, Index) || Index == g_OpenMenuBarIndex)
        {
            return 0;
        }

        MENUITEMINFOW Info;
        memset(&Info, 0, sizeof(Info));
        Info.cbSize = sizeof(Info);
        Info.fMask = MIIM_STATE | MIIM_SUBMENU;
        if (GetMenuItemInfoW(_this->m_hMenu, Index, TRUE, &Info) && Info.hSubMenu != nullptr &&
            (Info.fState & (MFS_DISABLED | MFS_GRAYED)) == 0)
        {
            // Close the current popup; ShowTopLevelMenu reopens the new item.
            g_PendingMenuBarIndex = Index;
            EndMenu();
        }
        return 0;
    }
    case WM_MEASUREITEM:
    {
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
        if (_this != nullptr)
        {
            _this->MeasureMenuItem((MEASUREITEMSTRUCT *)lParam);
        }
        return 0;
    }
    case WM_DRAWITEM:
    {
        CMainGui * _this = (CMainGui *)GetProp(hWnd, L"Class");
        if (_this != nullptr && _this->DrawMenuItem((DRAWITEMSTRUCT *)lParam))
        {
            return 0;
        }
        break;
    }
    case WM_DESTROY:
        Tracking = false;
        RemoveProp(hWnd, L"Class");
        return 0;
    default:
        return DefWindowProc(hWnd, uMsg, wParam, lParam);
    }
    return DefWindowProc(hWnd, uMsg, wParam, lParam);
}
