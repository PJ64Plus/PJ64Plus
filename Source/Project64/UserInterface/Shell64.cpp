#define NOMINMAX
#include "stdafx.h"

#include "../Settings/UISettings.h"
#include "Debugger/ScriptAPI/N64Image.h"
#include "MainWindow.h"
#include "RomBrowser.h"
#include "Shell64.h"
#include "ThemeColors.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <deque>
#include <fstream>

namespace
{
const wchar_t SHELL_CLASS_NAME[] = L"Project64Shell64";
const wchar_t ShellMenuSeparatorMarker = (wchar_t)0xE000;

const DWORD XINPUT_GAMEPAD_DPAD_UP = 0x0001;
const DWORD XINPUT_GAMEPAD_DPAD_DOWN = 0x0002;
const DWORD XINPUT_GAMEPAD_DPAD_LEFT = 0x0004;
const DWORD XINPUT_GAMEPAD_DPAD_RIGHT = 0x0008;
const DWORD XINPUT_GAMEPAD_START = 0x0010;
const DWORD XINPUT_GAMEPAD_BACK = 0x0020;
const DWORD XINPUT_GAMEPAD_A = 0x1000;
const DWORD XINPUT_GAMEPAD_B = 0x2000;
const DWORD XINPUT_GAMEPAD_Y = 0x8000;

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

HICON LoadShellIcon(UINT ResourceId, int Size)
{
    HICON Icon = (HICON)::LoadImage(GetModuleHandle(nullptr), MAKEINTRESOURCE(ResourceId), IMAGE_ICON, Size, Size, LR_DEFAULTCOLOR);
    if (Icon == nullptr)
    {
        Icon = (HICON)::LoadImage(GetModuleHandle(nullptr), MAKEINTRESOURCE(ResourceId), IMAGE_ICON, 0, 0, LR_DEFAULTCOLOR | LR_DEFAULTSIZE);
    }
    return Icon;
}

void DrawShellIcon(HDC hdc, int X, int Y, HICON Icon, int Size)
{
    if (Icon != nullptr)
    {
        ::DrawIconEx(hdc, X, Y, Icon, Size, Size, 0, nullptr, DI_NORMAL);
    }
}

void ThemePopupMenuItems(HMENU Menu, std::deque<std::wstring> & Labels)
{
    if (Menu == nullptr)
    {
        return;
    }

    int Count = ::GetMenuItemCount(Menu);
    for (int Position = 0; Position < Count; Position++)
    {
        MENUITEMINFOW Info;
        memset(&Info, 0, sizeof(Info));
        Info.cbSize = sizeof(Info);
        Info.fMask = MIIM_FTYPE | MIIM_SUBMENU;
        if (!::GetMenuItemInfoW(Menu, Position, TRUE, &Info))
        {
            continue;
        }

        std::wstring Label;
        if ((Info.fType & MFT_SEPARATOR) != 0)
        {
            Label.assign(1, ShellMenuSeparatorMarker);
        }
        else
        {
            wchar_t Text[512];
            memset(Text, 0, sizeof(Text));
            ::GetMenuStringW(Menu, Position, Text, (int)_countof(Text), MF_BYPOSITION);
            Label = Text;
        }

        Labels.push_back(Label);
        ULONG_PTR ItemData = (ULONG_PTR)Labels.back().c_str();
        if (Info.hSubMenu != nullptr)
        {
            ThemePopupMenuItems(Info.hSubMenu, Labels);
        }

        Info.fMask = MIIM_FTYPE | MIIM_DATA;
        Info.fType |= MFT_OWNERDRAW;
        Info.dwItemData = ItemData;
        ::SetMenuItemInfoW(Menu, Position, TRUE, &Info);
    }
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

COLORREF ShellColor_Background(void)
{
    return RGB(0x0B, 0x0F, 0x13);
}
COLORREF ShellColor_Surface(void)
{
    return RGB(0x15, 0x1D, 0x23);
}
COLORREF ShellColor_Well(void)
{
    return RGB(0x10, 0x16, 0x1B);
}
COLORREF ShellColor_Border(void)
{
    return RGB(0x2D, 0x34, 0x38);
}
COLORREF ShellColor_Accent(void)
{
    return RGB(0x35, 0xBD, 0xA9);
}
COLORREF ShellColor_AccentTint(void)
{
    return RGB(0x12, 0x31, 0x2D);
}
COLORREF ShellColor_Text(void)
{
    return RGB(0xDC, 0xE4, 0xE6);
}
COLORREF ShellColor_Muted(void)
{
    return RGB(0x8C, 0x99, 0x9E);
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

RECT FitRectKeepAspect(const RECT & Target, int ImageWidth, int ImageHeight)
{
    RECT Fitted = Target;
    if (ImageWidth <= 0 || ImageHeight <= 0)
    {
        return Fitted;
    }

    int TargetWidth = Target.right - Target.left;
    int TargetHeight = Target.bottom - Target.top;
    float ScaleX = (float)TargetWidth / (float)ImageWidth;
    float ScaleY = (float)TargetHeight / (float)ImageHeight;
    float Scale = ScaleX < ScaleY ? ScaleX : ScaleY;
    int Width = (int)((float)ImageWidth * Scale + 0.5f);
    int Height = (int)((float)ImageHeight * Scale + 0.5f);
    if (Width < 1)
    {
        Width = 1;
    }
    if (Height < 1)
    {
        Height = 1;
    }

    Fitted.left = Target.left + (TargetWidth - Width) / 2;
    Fitted.top = Target.top + (TargetHeight - Height) / 2;
    Fitted.right = Fitted.left + Width;
    Fitted.bottom = Fitted.top + Height;
    return Fitted;
}

void PaintCoverFitted(HDC hdc, HBITMAP CoverBitmap, const RECT & Target)
{
    if (CoverBitmap == nullptr)
    {
        return;
    }

    BITMAP bm;
    memset(&bm, 0, sizeof(bm));
    GetObject(CoverBitmap, sizeof(bm), &bm);
    RECT Fitted = FitRectKeepAspect(Target, bm.bmWidth, bm.bmHeight);

    HDC MemDC = CreateCompatibleDC(hdc);
    HGDIOBJ OldBitmap = SelectObject(MemDC, CoverBitmap);

    // Downscaled artwork needs halftone filtering; the default mode is harsh.
    int OldStretchMode = GetStretchBltMode(hdc);
    POINT OldBrushOrg;
    GetBrushOrgEx(hdc, &OldBrushOrg);
    SetStretchBltMode(hdc, HALFTONE);
    SetBrushOrgEx(hdc, 0, 0, nullptr);

    StretchBlt(hdc, Fitted.left, Fitted.top, Fitted.right - Fitted.left, Fitted.bottom - Fitted.top,
               MemDC, 0, 0, bm.bmWidth, bm.bmHeight, SRCCOPY);

    SetStretchBltMode(hdc, OldStretchMode);
    SetBrushOrgEx(hdc, OldBrushOrg.x, OldBrushOrg.y, nullptr);
    SelectObject(MemDC, OldBitmap);
    DeleteDC(MemDC);
}

struct FONT_FACE_CHECK
{
    const wchar_t * Face;
    bool Found;
};

int CALLBACK EnumThemeFontFace(const LOGFONTW * LogFont, const TEXTMETRICW *, DWORD, LPARAM Param)
{
    FONT_FACE_CHECK * Check = (FONT_FACE_CHECK *)Param;
    if (LogFont != nullptr && _wcsicmp(LogFont->lfFaceName, Check->Face) == 0)
    {
        Check->Found = true;
        return 0;
    }
    return 1;
}

bool FontFaceAvailable(const wchar_t * Face)
{
    FONT_FACE_CHECK Check;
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
    const wchar_t * Face = L"Segoe UI";
    if (Weight >= FW_SEMIBOLD)
    {
        if (FontFaceAvailable(L"Segoe UI Variable Text Semibold"))
        {
            Face = L"Segoe UI Variable Text Semibold";
        }
        else if (FontFaceAvailable(L"Segoe UI Semibold"))
        {
            Face = L"Segoe UI Semibold";
        }
    }
    else if (FontFaceAvailable(L"Segoe UI Variable Text"))
    {
        Face = L"Segoe UI Variable Text";
    }

    return CreateFontW(-Height, 0, 0, 0, Weight, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Face);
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

std::string NormalizeCoverName(const std::string & Value)
{
    std::string Name = Value;
    size_t Dot = Name.find_last_of('.');
    if (Dot != std::string::npos)
    {
        Name.erase(Dot);
    }

    std::string Normalized;
    int Depth = 0;
    for (size_t i = 0; i < Name.length(); i++)
    {
        unsigned char c = (unsigned char)Name[i];
        if (c == '(' || c == '[' || c == '{')
        {
            Depth++;
            continue;
        }
        if (c == ')' || c == ']' || c == '}')
        {
            if (Depth > 0)
            {
                Depth--;
            }
            continue;
        }
        if (Depth > 0)
        {
            continue;
        }
        Normalized.push_back(std::isalnum(c) ? (char)std::tolower(c) : ' ');
    }

    std::string Collapsed;
    for (size_t i = 0; i < Normalized.length(); i++)
    {
        if (Normalized[i] != ' ' || (Collapsed.length() > 0 && Collapsed[Collapsed.length() - 1] != ' '))
        {
            Collapsed.push_back(Normalized[i]);
        }
    }
    while (!Collapsed.empty() && Collapsed[0] == ' ')
    {
        Collapsed.erase(0, 1);
    }
    while (!Collapsed.empty() && Collapsed[Collapsed.length() - 1] == ' ')
    {
        Collapsed.erase(Collapsed.length() - 1);
    }

    const char * LeadingThe = "the ";
    if (Collapsed.compare(0, strlen(LeadingThe), LeadingThe) == 0)
    {
        Collapsed.erase(0, strlen(LeadingThe));
    }
    const char * TrailingThe = " the";
    if (Collapsed.length() >= strlen(TrailingThe) &&
        Collapsed.compare(Collapsed.length() - strlen(TrailingThe), strlen(TrailingThe), TrailingThe) == 0)
    {
        Collapsed.erase(Collapsed.length() - strlen(TrailingThe));
    }
    return Collapsed;
}

void AddCoverKey(std::vector<std::string> & Keys, const std::string & Key)
{
    if (Key.empty())
    {
        return;
    }
    for (size_t i = 0; i < Keys.size(); i++)
    {
        if (Keys[i] == Key)
        {
            return;
        }
    }
    Keys.push_back(Key);
}

std::vector<std::string> CoverNameKeys(const std::string & Value)
{
    std::vector<std::string> Keys;
    std::string Primary = NormalizeCoverName(Value);
    AddCoverKey(Keys, Primary);

    // ROM names often start with a release number ("007 - GoldenEye"), while
    // cover packs usually do not. Keep the primary key first so exact matches
    // always win over the looser aliases.
    size_t Space = Primary.find(' ');
    std::string WithoutNumber = Primary;
    if (Space != std::string::npos)
    {
        bool AllDigits = true;
        for (size_t i = 0; i < Space; i++)
        {
            if (!std::isdigit((unsigned char)Primary[i]))
            {
                AllDigits = false;
                break;
            }
        }
        if (AllDigits)
        {
            WithoutNumber = Primary.substr(Space + 1);
        }
    }
    AddCoverKey(Keys, WithoutNumber);

    const char * LeadingThe = "the ";
    if (WithoutNumber.compare(0, strlen(LeadingThe), LeadingThe) == 0)
    {
        AddCoverKey(Keys, WithoutNumber.substr(strlen(LeadingThe)));
    }
    return Keys;
}

std::string SortedCoverKey(const std::string & Value)
{
    std::vector<std::string> Words;
    size_t Start = 0;
    for (size_t i = 0; i <= Value.length(); i++)
    {
        if (i == Value.length() || Value[i] == ' ')
        {
            if (i > Start)
            {
                Words.push_back(Value.substr(Start, i - Start));
            }
            Start = i + 1;
        }
    }
    std::sort(Words.begin(), Words.end());

    std::string Sorted;
    for (size_t i = 0; i < Words.size(); i++)
    {
        if (!Sorted.empty())
        {
            Sorted += ' ';
        }
        Sorted += Words[i];
    }
    return Sorted;
}

std::wstring ToWide(const char * Value)
{
    return Value == nullptr ? std::wstring() : stdstr(Value).ToUTF16();
}

std::string LowerAscii(const std::string & Value)
{
    std::string Lower = Value;
    for (size_t i = 0; i < Lower.length(); i++)
    {
        Lower[i] = (char)std::tolower((unsigned char)Lower[i]);
    }
    return Lower;
}

bool ContainsAscii(const std::string & Haystack, const std::string & Needle)
{
    return Needle.empty() || LowerAscii(Haystack).find(Needle) != std::string::npos;
}

std::string SortTitle(const CRomList::ROM_INFO * Info)
{
    if (Info == nullptr)
    {
        return std::string();
    }
    const char * Title = Info->GoodName;
    if (Title == nullptr || Title[0] == 0 || strcmp(Title, "#340#") == 0)
    {
        Title = Info->FileName;
    }
    std::string Key = LowerAscii(Title == nullptr ? "" : Title);
    if (Key.compare(0, 4, "the ") == 0)
    {
        Key.erase(0, 4);
    }
    return Key;
}

void AddCoverIndexKeys(std::map<std::string, std::string> & Index, const std::string & FileName, const std::string & Stem)
{
    std::vector<std::string> Keys = CoverNameKeys(Stem);
    for (size_t i = 0; i < Keys.size(); i++)
    {
        if (Index.find(Keys[i]) == Index.end())
        {
            Index.insert(std::map<std::string, std::string>::value_type(Keys[i], FileName));
        }
        std::string Sorted = SortedCoverKey(Keys[i]);
        if (!Sorted.empty() && Sorted != Keys[i] && Index.find(Sorted) == Index.end())
        {
            Index.insert(std::map<std::string, std::string>::value_type(Sorted, FileName));
        }
    }
}
} // namespace

CShell64::CShell64(CRomBrowser & RomBrowser, HWND Parent) :
    m_RomBrowser(RomBrowser),
    m_Parent(Parent),
    m_hWnd(nullptr),
    m_RecentOnly(false),
    m_ViewMode(ShellView_Grid),
    m_Cursor(0),
    m_SelectedRom(-1),
    m_HoverTile(-1),
    m_HoverSidebar(-1),
    m_HoverHit(Hit_None),
    m_ScrollY(0),
    m_ContentHeight(0),
    m_ClientWidth(0),
    m_ClientHeight(0),
    m_DraggingThumb(false),
    m_DragStartY(0),
    m_DragStartScroll(0),
    m_Caret(0),
    m_SearchFocused(false),
    m_SearchRect{0, 0, 0, 0},
    m_SearchClearRect{0, 0, 0, 0},
    m_ViewTableRect{0, 0, 0, 0},
    m_ViewGridRect{0, 0, 0, 0},
    m_CoverIndexBuilt(false),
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

    m_TitleFont = CreateThemeFont(Scaled(20, Scale), FW_SEMIBOLD);
    m_UiFont = CreateThemeFont(Scaled(13, Scale), FW_NORMAL);
    m_SmallFont = CreateThemeFont(Scaled(11, Scale), FW_NORMAL);
}

CShell64::~CShell64(void)
{
    Destroy();
}

bool CShell64::RegisterShellClass(void)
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

bool CShell64::Create(void)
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
        m_XInputGetState = (SHELL64_XINPUTGETSTATE)GetProcAddress(m_XInputModule, "XInputGetState");
    }
    if (m_XInputGetState != nullptr)
    {
        m_PollTimer = SetTimer(m_hWnd, XINPUT_TIMER_ID, 120, nullptr);
    }
    return true;
}

void CShell64::Destroy(void)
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

void CShell64::Show(bool ShowWindowFlag)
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
        SetSearchFocus(false);
        ShowWindow(m_hWnd, SW_HIDE);
    }
    InvalidateRect(m_hWnd, nullptr, TRUE);
}

void CShell64::Refresh(void)
{
    // Drop cached cover lookups so covers added while the shell was hidden
    // are picked up on the next refresh.
    m_CoverIndexBuilt = false;
    ReleaseCovers();
    BuildView();
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CShell64::Resize(int Width, int Height)
{
    m_ClientWidth = Width;
    m_ClientHeight = Height;
    if (m_hWnd != nullptr)
    {
        MoveWindow(m_hWnd, 0, 0, Width, Height, FALSE);
        OnSize(Width, Height);
    }
}

int CShell64::SidebarWidth(void) const
{
    return Scaled(220, ShellScale());
}

int CShell64::TopBarHeight(void) const
{
    return Scaled(88, ShellScale());
}

int CShell64::TileColumns(void) const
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

int CShell64::TableHeaderHeight(void) const
{
    return Scaled(34, ShellScale());
}

int CShell64::TableRowHeight(void) const
{
    return Scaled(52, ShellScale());
}

RECT CShell64::ContentRect(const RECT & Client) const
{
    float Scale = ShellScale();
    int Margin = Scaled(12, Scale);
    int Gutter = Scaled(16, Scale);
    int Top = TopBarHeight() + Scaled(4, Scale);
    if (m_ViewMode == ShellView_Table)
    {
        Top += TableHeaderHeight();
    }

    RECT Content;
    Content.left = SidebarWidth() + Margin;
    Content.top = Top;
    Content.right = ShellMax(Content.left + 1, Client.right - Margin - Gutter);
    Content.bottom = ShellMax(Content.top + 1, Client.bottom - Margin);
    return Content;
}

void CShell64::UpdateTopBarRects(const RECT & Client)
{
    float Scale = ShellScale();
    int Margin = Scaled(24, Scale);
    int Gap = Scaled(10, Scale);
    int Height = Scaled(30, Scale);
    int Top = Scaled(12, Scale);
    int ButtonWidth = Scaled(68, Scale);
    int SearchWidth = Scaled(220, Scale);

    int Right = Client.right - Margin;
    int TitleRight = SidebarWidth() + Scaled(190, Scale);
    int Available = Right - TitleRight;
    int Needed = ButtonWidth * 2 + Gap * 2 + SearchWidth;
    if (Available < Needed)
    {
        SearchWidth = ShellMax(Scaled(90, Scale), Available - ButtonWidth * 2 - Gap * 2);
        if (Right - ButtonWidth * 2 - Gap * 2 - SearchWidth < TitleRight)
        {
            ButtonWidth = Scaled(52, Scale);
        }
    }

    m_ViewGridRect.left = Right - SearchWidth - Gap - ButtonWidth;
    m_ViewGridRect.top = Top;
    m_ViewGridRect.right = m_ViewGridRect.left + ButtonWidth;
    m_ViewGridRect.bottom = Top + Height;

    m_ViewTableRect.left = m_ViewGridRect.left - Gap - ButtonWidth;
    m_ViewTableRect.top = Top;
    m_ViewTableRect.right = m_ViewTableRect.left + ButtonWidth;
    m_ViewTableRect.bottom = Top + Height;

    m_SearchRect.left = Right - SearchWidth;
    m_SearchRect.top = Top;
    m_SearchRect.right = Right;
    m_SearchRect.bottom = Top + Height;

    int ClearSize = Scaled(16, Scale);
    int ClearGap = Scaled(5, Scale);
    m_SearchClearRect.left = Right - ClearGap - ClearSize;
    m_SearchClearRect.top = Top + (Height - ClearSize) / 2;
    m_SearchClearRect.right = m_SearchClearRect.left + ClearSize;
    m_SearchClearRect.bottom = m_SearchClearRect.top + ClearSize;
}

void CShell64::OnSize(int Width, int Height)
{
    m_ClientWidth = Width;
    m_ClientHeight = Height;
    RECT Client = {0, 0, Width, Height};
    UpdateTopBarRects(Client);
    BuildView();
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CShell64::ScrollTo(int Offset)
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
    if (m_ViewMode == ShellView_Table)
    {
        BuildRows();
    }
    else
    {
        BuildTiles();
    }
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

std::wstring CShell64::DisplayTitle(const CRomList::ROM_INFO * Info) const
{
    if (Info == nullptr)
    {
        return std::wstring();
    }
    const char * Title = Info->GoodName;
    if (Title == nullptr || Title[0] == 0 || strcmp(Title, "#340#") == 0)
    {
        Title = Info->FileName;
    }
    return ToWide(Title);
}

std::wstring CShell64::MetaLine(const CRomList::ROM_INFO * Info) const
{
    if (Info == nullptr)
    {
        return std::wstring();
    }

    std::string Meta;
    if (Info->Status[0] != 0 && strcmp(Info->Status, "Unknown") != 0)
    {
        Meta = Info->Status;
    }
    if (Info->Genre[0] != 0)
    {
        if (!Meta.empty())
        {
            Meta += "  -  ";
        }
        Meta += Info->Genre;
    }
    if (Info->CartID[0] != 0)
    {
        if (!Meta.empty())
        {
            Meta += "  -  ";
        }
        Meta += Info->CartID;
    }
    if (Info->Players > 0)
    {
        if (!Meta.empty())
        {
            Meta += "  -  ";
        }
        Meta += stdstr_f("%dP", Info->Players);
    }
    return ToWide(Meta.empty() ? "Nintendo 64" : Meta.c_str());
}

bool CShell64::MatchesSearch(const CRomList::ROM_INFO * Info) const
{
    if (Info == nullptr || m_SearchText.empty())
    {
        return true;
    }

    stdstr QueryUtf;
    QueryUtf.FromUTF16(m_SearchText.c_str());
    std::string Query = LowerAscii(QueryUtf);
    if (Query.empty())
    {
        return true;
    }

    const char * Title = Info->GoodName;
    if (Title == nullptr || Title[0] == 0 || strcmp(Title, "#340#") == 0)
    {
        Title = Info->FileName;
    }

    const char * Fields[] = {
        Title, Info->Name, Info->FileName, Info->szFullFileName,
        Info->InternalName, Info->CartID, Info->Status, Info->Genre, Info->Developer};
    for (size_t i = 0; i < sizeof(Fields) / sizeof(Fields[0]); i++)
    {
        if (ContainsAscii(Fields[i] == nullptr ? "" : Fields[i], Query))
        {
            return true;
        }
    }
    return false;
}

void CShell64::BuildVisibleRoms(void)
{
    int PreviousRom = m_SelectedRom;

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

    m_VisibleRoms.clear();
    size_t RomCount = m_RomBrowser.RomInfoCount();
    for (size_t i = 0; i < RomCount; i++)
    {
        const CRomList::ROM_INFO * Info = m_RomBrowser.RomInfo(i);
        if (Info == nullptr || !MatchesSearch(Info))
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
        m_VisibleRoms.push_back((int)i);
    }

    std::sort(m_VisibleRoms.begin(), m_VisibleRoms.end(), [this](int Left, int Right) {
        std::string A = SortTitle(m_RomBrowser.RomInfo(Left));
        std::string B = SortTitle(m_RomBrowser.RomInfo(Right));
        return A < B;
    });

    if (m_VisibleRoms.empty())
    {
        m_Cursor = 0;
        m_SelectedRom = -1;
        return;
    }

    int Restored = -1;
    for (size_t i = 0; i < m_VisibleRoms.size(); i++)
    {
        if (m_VisibleRoms[i] == PreviousRom)
        {
            Restored = (int)i;
            break;
        }
    }
    m_Cursor = Restored >= 0 ? Restored : ShellMin(m_Cursor, (int)m_VisibleRoms.size() - 1);
    if (m_Cursor < 0)
    {
        m_Cursor = 0;
    }
    m_SelectedRom = m_VisibleRoms[m_Cursor];
}

void CShell64::BuildView(void)
{
    BuildVisibleRoms();
    if (m_ViewMode == ShellView_Table)
    {
        BuildRows();
    }
    else
    {
        BuildTiles();
    }
}

void CShell64::BuildRows(void)
{
    m_Rows.clear();

    float Scale = ShellScale();
    int Header = TableHeaderHeight();
    int RowHeight = TableRowHeight();
    int Margin = Scaled(12, Scale);
    int Gutter = Scaled(16, Scale);

    m_ContentHeight = TopBarHeight() + Header + Margin +
                      (int)m_VisibleRoms.size() * RowHeight + Margin;
    m_ContentHeight = ShellMax(m_ContentHeight, m_ClientHeight);
    int MaxScroll = m_ContentHeight - m_ClientHeight;
    m_ScrollY = ShellMax(0, ShellMin(m_ScrollY, MaxScroll));

    int Left = SidebarWidth() + Margin;
    int Right = ShellMax(Left + 1, m_ClientWidth - Margin - Gutter);

    for (size_t i = 0; i < m_VisibleRoms.size(); i++)
    {
        const CRomList::ROM_INFO * Info = m_RomBrowser.RomInfo(m_VisibleRoms[i]);
        if (Info == nullptr)
        {
            continue;
        }

        SHELL_ROW Row;
        memset(&Row, 0, sizeof(Row));
        Row.Rect.left = Left;
        Row.Rect.top = TopBarHeight() + Header + Margin + (int)i * RowHeight - m_ScrollY;
        Row.Rect.right = Right;
        Row.Rect.bottom = Row.Rect.top + RowHeight;
        Row.RomIndex = m_VisibleRoms[i];
        Row.Title = DisplayTitle(Info);
        Row.CartID = Info->CartID[0] != 0 ? ToWide(Info->CartID) : std::wstring(L"—");
        Row.Status = Info->Status[0] != 0 && strcmp(Info->Status, "Unknown") != 0
                         ? ToWide(Info->Status)
                         : std::wstring(L"—");
        Row.Genre = Info->Genre[0] != 0 ? ToWide(Info->Genre) : std::wstring(L"—");
        Row.Players = Info->Players > 0 ? stdstr_f("%d", Info->Players).ToUTF16() : std::wstring(L"—");
        Row.FileName = Info->FileName[0] != 0 ? ToWide(Info->FileName) : std::wstring(L"—");
        m_Rows.push_back(Row);
    }

    if (m_Cursor >= (int)m_Rows.size())
    {
        m_Cursor = m_Rows.empty() ? 0 : (int)m_Rows.size() - 1;
        if (!m_Rows.empty())
        {
            m_SelectedRom = m_Rows[m_Cursor].RomIndex;
        }
    }
}

void CShell64::BuildTiles(void)
{
    m_Tiles.clear();

    float Scale = ShellScale();
    int Top = TopBarHeight();
    int Margin = Scaled(24, Scale);
    int TileWidth = Scaled(210, Scale);
    int TileHeight = Scaled(250, Scale);
    int Gap = Scaled(18, Scale);
    int Columns = ShellMax(1, TileColumns());

    int Rows = (int)((m_VisibleRoms.size() + (size_t)(Columns - 1)) / (size_t)Columns);
    m_ContentHeight = Rows <= 0 ? m_ClientHeight : Top + Margin + Rows * (TileHeight + Gap) + Margin;
    m_ContentHeight = ShellMax(m_ContentHeight, m_ClientHeight);
    int MaxScroll = m_ContentHeight - m_ClientHeight;
    m_ScrollY = ShellMax(0, ShellMin(m_ScrollY, MaxScroll));

    for (size_t Index = 0; Index < m_VisibleRoms.size(); Index++)
    {
        const CRomList::ROM_INFO * Info = m_RomBrowser.RomInfo(m_VisibleRoms[Index]);
        if (Info == nullptr)
        {
            continue;
        }

        SHELL_TILE Tile;
        memset(&Tile, 0, sizeof(Tile));
        int Column = (int)(Index % (size_t)Columns);
        int Row = (int)(Index / (size_t)Columns);
        Tile.Rect.left = SidebarWidth() + Margin + Column * (TileWidth + Gap);
        Tile.Rect.top = Top + Margin + Row * (TileHeight + Gap) - m_ScrollY;
        Tile.Rect.right = Tile.Rect.left + TileWidth;
        Tile.Rect.bottom = Tile.Rect.top + TileHeight;
        Tile.RomIndex = m_VisibleRoms[Index];
        Tile.Title = DisplayTitle(Info);
        Tile.Subtitle = MetaLine(Info);
        m_Tiles.push_back(Tile);
    }

    if (m_Cursor >= (int)m_Tiles.size())
    {
        m_Cursor = m_Tiles.empty() ? 0 : (int)m_Tiles.size() - 1;
    }
}

void CShell64::DrawBackground(HDC hdc, const RECT & rc)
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

void CShell64::DrawSearchBox(HDC hdc, const RECT & rc)
{
    float Scale = ShellScale();
    FillRect(hdc, &rc, m_WellBrush);
    FrameRect(hdc, &rc, m_SearchFocused ? m_AccentBrush : m_BorderBrush);

    const int IconSize = Scaled(16, Scale);
    const UINT SearchIcon = m_SearchFocused ? IDI_SearchAccent : IDI_SearchMuted;
    CIcon Search = LoadShellIcon(SearchIcon, IconSize);
    DrawShellIcon(hdc, rc.left + Scaled(8, Scale), rc.top + (rc.bottom - rc.top - IconSize) / 2, Search, IconSize);

    RECT Text = rc;
    Text.left += Scaled(32, Scale);
    Text.right -= Scaled(6, Scale);
    if (!m_SearchText.empty())
    {
        Text.right = ShellMin(Text.right, m_SearchClearRect.left - Scaled(4, Scale));
    }

    HGDIOBJ OldFont = SelectObject(hdc, m_UiFont);
    SetBkMode(hdc, TRANSPARENT);
    if (m_SearchText.empty() && !m_SearchFocused)
    {
        SetTextColor(hdc, ShellColor_Muted());
        DrawTextW(hdc, L"Search ROMs...", -1, &Text, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    }
    else
    {
        SetTextColor(hdc, ShellColor_Text());
        DrawTextW(hdc, m_SearchText.c_str(), (int)m_SearchText.length(), &Text,
                  DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);

        if (m_SearchFocused && Text.left <= Text.right)
        {
            SIZE CaretSize;
            memset(&CaretSize, 0, sizeof(CaretSize));
            size_t Caret = ShellMin(m_Caret, m_SearchText.length());
            GetTextExtentPoint32W(hdc, m_SearchText.c_str(), (int)Caret, &CaretSize);
            int X = ShellMin(Text.left + CaretSize.cx, Text.right);
            int Top = rc.top + Scaled(5, Scale);
            int Bottom = rc.bottom - Scaled(5, Scale);
            RECT CaretRect = {X, Top, X + 1, Bottom};
            FillRect(hdc, &CaretRect, m_AccentBrush);
        }
    }
    SelectObject(hdc, OldFont);

    if (!m_SearchText.empty())
    {
        bool Hovered = m_HoverHit == Hit_SearchClear;
        if (Hovered)
        {
            FillRect(hdc, &m_SearchClearRect, m_AccentTintBrush);
        }

        const UINT ClearIcon = Hovered ? IDI_ClearAccent : IDI_ClearMuted;
        CIcon Clear = LoadShellIcon(ClearIcon, IconSize);
        DrawShellIcon(hdc, m_SearchClearRect.left + (m_SearchClearRect.right - m_SearchClearRect.left - IconSize) / 2,
                      m_SearchClearRect.top + (m_SearchClearRect.bottom - m_SearchClearRect.top - IconSize) / 2, Clear, IconSize);
    }
}

void CShell64::DrawViewButtons(HDC hdc)
{
    const wchar_t * Labels[ShellView_Count] = {L"Tabel", L"Grid"};
    const UINT Icons[ShellView_Count][2] = {{IDI_ListMuted, IDI_ListAccent}, {IDI_GridMuted, IDI_GridAccent}};
    const RECT * Rects[ShellView_Count] = {&m_ViewTableRect, &m_ViewGridRect};
    const int Hits[ShellView_Count] = {Hit_ViewTable, Hit_ViewGrid};

    float Scale = ShellScale();
    const int IconSize = Scaled(14, Scale);
    HGDIOBJ OldFont = SelectObject(hdc, m_SmallFont);
    SetBkMode(hdc, TRANSPARENT);
    for (int i = 0; i < ShellView_Count; i++)
    {
        RECT Button = *Rects[i];
        bool Active = m_ViewMode == i;
        bool Hovered = m_HoverHit == Hits[i];
        FillRect(hdc, &Button, Active ? m_AccentTintBrush : m_WellBrush);
        FrameRect(hdc, &Button, Active ? m_AccentBrush : m_BorderBrush);

        int IconX = Button.left + Scaled(6, Scale);
        int IconY = Button.top + (Button.bottom - Button.top - IconSize) / 2;
        CIcon Icon = LoadShellIcon(Icons[i][Active || Hovered ? 1 : 0], IconSize);
        DrawShellIcon(hdc, IconX, IconY, Icon, IconSize);

        RECT Text = Button;
        Text.left += Scaled(24, Scale);
        SetTextColor(hdc, Active || Hovered ? ShellColor_Accent() : ShellColor_Muted());
        DrawTextW(hdc, Labels[i], (int)wcslen(Labels[i]), &Text,
                  DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    }
    SelectObject(hdc, OldFont);
}

void CShell64::DrawTopBar(HDC hdc, const RECT & rc)
{
    UpdateTopBarRects(rc);

    float Scale = ShellScale();
    int Left = SidebarWidth() + Scaled(24, Scale);

    SetTextColor(hdc, ShellColor_Text());
    SetBkMode(hdc, TRANSPARENT);
    HGDIOBJ OldFont = SelectObject(hdc, m_TitleFont);
    std::wstring Title = L"PROJECT64";
    TextOutW(hdc, Left, Scaled(14, Scale), Title.c_str(), (int)Title.length());

    SelectObject(hdc, m_SmallFont);
    SetTextColor(hdc, ShellColor_Accent());
    std::wstring Sub = L"SHELL64";
    TextOutW(hdc, Left, Scaled(44, Scale), Sub.c_str(), (int)Sub.length());

    SetTextColor(hdc, ShellColor_Muted());
    std::wstring Count = stdstr_f("%d games", (int)m_VisibleRoms.size()).ToUTF16();
    RECT CountRect;
    CountRect.left = m_SearchRect.left;
    CountRect.top = m_SearchRect.bottom + Scaled(4, Scale);
    CountRect.right = m_SearchRect.right;
    CountRect.bottom = CountRect.top + Scaled(22, Scale);
    DrawTextW(hdc, Count.c_str(), (int)Count.length(), &CountRect, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);

    SelectObject(hdc, OldFont);

    DrawSearchBox(hdc, m_SearchRect);
    DrawViewButtons(hdc);
}

void CShell64::DrawSidebar(HDC hdc, const RECT & rc)
{
    float Scale = ShellScale();
    const wchar_t * Items[Sidebar_Count] = {L"Library", L"Recent"};
    const UINT Icons[Sidebar_Count][2] = {{IDI_LibraryMuted, IDI_LibraryAccent}, {IDI_HistoryMuted, IDI_HistoryAccent}};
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

        const int IconSize = Scaled(18, Scale);
        CIcon Icon = LoadShellIcon(Icons[i][Active || m_HoverSidebar == i ? 1 : 0], IconSize);
        DrawShellIcon(hdc, Item.left + Scaled(7, Scale), Item.top + (Item.bottom - Item.top - IconSize) / 2, Icon, IconSize);

        HGDIOBJ OldFont = SelectObject(hdc, m_UiFont);
        SetTextColor(hdc, Active || m_HoverSidebar == i ? ShellColor_Text() : ShellColor_Muted());
        RECT Text = Item;
        Text.left += Scaled(33, Scale);
        DrawTextW(hdc, Items[i], (int)wcslen(Items[i]), &Text, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
        SelectObject(hdc, OldFont);
    }

    HGDIOBJ OldFont = SelectObject(hdc, m_SmallFont);
    SetTextColor(hdc, ShellColor_Muted());
    std::wstring Hint = L"/ or click: search\nTab / Y: switch view\nEnter / A: launch";
    RECT HintRect;
    HintRect.left = Left;
    HintRect.top = rc.bottom - Scaled(54, Scale);
    HintRect.right = SidebarWidth() - Left;
    HintRect.bottom = rc.bottom - Scaled(10, Scale);
    DrawTextW(hdc, Hint.c_str(), (int)Hint.length(), &HintRect, DT_LEFT | DT_WORDBREAK);
    SelectObject(hdc, OldFont);
}

void CShell64::DrawContent(HDC hdc, const RECT & rc)
{
    if (m_ViewMode == ShellView_Table)
    {
        DrawTable(hdc, rc);
    }
    else
    {
        DrawTiles(hdc, rc);
    }
}

void CShell64::DrawTable(HDC hdc, const RECT & rc)
{
    float Scale = ShellScale();
    RECT Content = ContentRect(rc);
    int Width = Content.right - Content.left;
    float Weights[6] = {0.40f, 0.07f, 0.11f, 0.11f, 0.05f, 0.26f};
    int ColumnWidths[6];
    int Remaining = Width;
    for (int i = 0; i < 6; i++)
    {
        if (i == 5)
        {
            ColumnWidths[i] = Remaining;
        }
        else
        {
            ColumnWidths[i] = (int)(Width * Weights[i] + 0.5f);
            Remaining -= ColumnWidths[i];
        }
    }

    const wchar_t * Headers[6] = {L"Game", L"ID", L"Status", L"Genre", L"Players", L"File"};
    RECT Header = Content;
    Header.top = TopBarHeight();
    Header.bottom = Header.top + TableHeaderHeight();
    FillRect(hdc, &Header, m_WellBrush);

    HGDIOBJ OldFont = SelectObject(hdc, m_SmallFont);
    SetBkMode(hdc, TRANSPARENT);
    RECT Cell = Header;
    for (int i = 0; i < 6; i++)
    {
        Cell.right = Cell.left + ColumnWidths[i];
        SetTextColor(hdc, ShellColor_Accent());
        DrawTextW(hdc, Headers[i], (int)wcslen(Headers[i]), &Cell,
                  DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        Cell.left = Cell.right;
    }
    SelectObject(hdc, OldFont);

    HPEN Pen = CreatePen(PS_SOLID, 1, ShellColor_Border());
    HGDIOBJ OldPen = SelectObject(hdc, Pen);
    MoveToEx(hdc, Header.left, Header.bottom - 1, nullptr);
    LineTo(hdc, rc.right, Header.bottom - 1);
    SelectObject(hdc, OldPen);
    DeleteObject(Pen);

    SaveDC(hdc);
    IntersectClipRect(hdc, Content.left, Content.top, Content.right, Content.bottom);

    OldFont = SelectObject(hdc, m_UiFont);
    for (size_t i = 0; i < m_Rows.size(); i++)
    {
        const SHELL_ROW & Row = m_Rows[i];
        if (Row.Rect.bottom < Content.top || Row.Rect.top > Content.bottom)
        {
            continue;
        }

        bool Focused = (int)i == m_Cursor;
        bool Hovered = (int)i == m_HoverTile;
        FillRect(hdc, &Row.Rect, Focused || Hovered ? m_AccentTintBrush : m_SurfaceBrush);
        if (Focused)
        {
            FrameRect(hdc, &Row.Rect, m_AccentBrush);
        }

        RECT Logo = Row.Rect;
        Logo.right = Row.Rect.left + ColumnWidths[0];
        int Pad = Scaled(4, Scale);
        Logo.left += Pad;
        Logo.right -= Pad;
        Logo.top = Row.Rect.top + Pad;
        Logo.bottom = Row.Rect.bottom - Pad;
        int MaxLogoWidth = (Logo.bottom - Logo.top) * 3;
        if (Logo.right - Logo.left > MaxLogoWidth)
        {
            Logo.right = Logo.left + MaxLogoWidth;
        }
        FillRect(hdc, &Logo, m_WellBrush);

        const CRomList::ROM_INFO * Info = m_RomBrowser.RomInfo(Row.RomIndex);
        HBITMAP CoverBitmap = Info == nullptr ? nullptr : LoadCover(Info);
        if (CoverBitmap != nullptr)
        {
            PaintCoverFitted(hdc, CoverBitmap, Logo);
        }
        else
        {
            std::wstring Letter = Row.Title.substr(0, 1);
            SetTextColor(hdc, ShellColor_Muted());
            DrawTextW(hdc, Letter.c_str(), (int)Letter.length(), &Logo,
                      DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        }

        const std::wstring Values[6] = {
            Row.Title, Row.CartID, Row.Status, Row.Genre, Row.Players, Row.FileName};
        RECT RowCell = Row.Rect;
        for (int c = 0; c < 6; c++)
        {
            RowCell.right = RowCell.left + ColumnWidths[c];
            RECT TextCell = RowCell;
            if (c == 0)
            {
                TextCell.left = Logo.right + Scaled(8, Scale);
            }
            if (Focused && c == 0)
            {
                SetTextColor(hdc, ShellColor_Accent());
            }
            else
            {
                SetTextColor(hdc, c == 0 ? ShellColor_Text() : ShellColor_Muted());
            }
            DrawTextW(hdc, Values[c].c_str(), (int)Values[c].length(), &TextCell,
                      DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
            RowCell.left = RowCell.right;
        }
    }
    SelectObject(hdc, OldFont);

    RestoreDC(hdc, -1);
    DrawScrollBar(hdc, rc);
}

void CShell64::DrawTiles(HDC hdc, const RECT & rc)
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

        bool Focused = ((int)i == m_Cursor);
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
        HBITMAP CoverBitmap = Info == nullptr ? nullptr : LoadCover(Info);
        FillRect(hdc, &Cover, m_WellBrush);
        if (CoverBitmap != nullptr)
        {
            PaintCoverFitted(hdc, CoverBitmap, Cover);
        }
        else
        {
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

RECT CShell64::ScrollBarTrack(const RECT & Client) const
{
    float Scale = ShellScale();
    int Width = Scaled(8, Scale);
    int Margin = Scaled(4, Scale);

    RECT Track;
    Track.left = Client.right - Width - Margin;
    Track.top = TopBarHeight() + (m_ViewMode == ShellView_Table ? TableHeaderHeight() + Scaled(4, Scale) : Scaled(8, Scale));
    Track.right = Track.left + Width;
    Track.bottom = Client.bottom - Scaled(8, Scale);
    return Track;
}

RECT CShell64::ScrollBarThumb(const RECT & Client) const
{
    RECT Thumb = ScrollBarTrack(Client);
    int Max = m_ContentHeight - m_ClientHeight;
    int TrackHeight = Thumb.bottom - Thumb.top;
    float Scale = ShellScale();
    int ThumbHeight = ShellMax(Scaled(40, Scale), TrackHeight * m_ClientHeight / ShellMax(1, m_ContentHeight));
    int Pos = Thumb.top;
    if (Max > 0 && TrackHeight > ThumbHeight)
    {
        Pos += (TrackHeight - ThumbHeight) * m_ScrollY / Max;
    }
    Thumb.top = Pos;
    Thumb.bottom = Pos + ThumbHeight;
    return Thumb;
}

int CShell64::ScrollBarHitTest(int X, int Y, const RECT & Client) const
{
    if (m_ContentHeight - m_ClientHeight <= 0)
    {
        return ScrollHit_None;
    }

    int Slop = Scaled(6, ShellScale());
    RECT Track = ScrollBarTrack(Client);
    RECT Hit = Track;
    Hit.left -= Slop;
    Hit.right += Slop;
    if (!PtInRect(&Hit, POINT{X, Y}))
    {
        return ScrollHit_None;
    }

    RECT Thumb = ScrollBarThumb(Client);
    if (Y < Thumb.top)
    {
        return ScrollHit_Above;
    }
    if (Y >= Thumb.bottom)
    {
        return ScrollHit_Below;
    }
    return ScrollHit_Thumb;
}

void CShell64::DrawScrollBar(HDC hdc, const RECT & rc)
{
    if (m_ContentHeight - m_ClientHeight <= 0)
    {
        return;
    }

    RECT Track = ScrollBarTrack(rc);
    RECT Thumb = ScrollBarThumb(rc);
    FillRect(hdc, &Track, m_WellBrush);
    FillRect(hdc, &Thumb, m_AccentBrush);
}

void CShell64::OnPaint(HDC hdc)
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
    DrawContent(MemDC, rc);

    BitBlt(hdc, 0, 0, rc.right, rc.bottom, MemDC, 0, 0, SRCCOPY);

    SelectObject(MemDC, OldBitmap);
    DeleteObject(MemBitmap);
    DeleteDC(MemDC);
}

int CShell64::TileAt(int X, int Y) const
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

int CShell64::RowAt(int X, int Y) const
{
    for (size_t i = 0; i < m_Rows.size(); i++)
    {
        if (PtInRect(&m_Rows[i].Rect, POINT{X, Y}))
        {
            return (int)i;
        }
    }
    return -1;
}

CShell64::SHELL_HIT CShell64::HitTest(int X, int Y, const RECT & Client) const
{
    if (!m_SearchText.empty() && PtInRect(&m_SearchClearRect, POINT{X, Y}))
    {
        return Hit_SearchClear;
    }
    if (PtInRect(&m_SearchRect, POINT{X, Y}))
    {
        return Hit_Search;
    }
    if (PtInRect(&m_ViewTableRect, POINT{X, Y}))
    {
        return Hit_ViewTable;
    }
    if (PtInRect(&m_ViewGridRect, POINT{X, Y}))
    {
        return Hit_ViewGrid;
    }

    switch (ScrollBarHitTest(X, Y, Client))
    {
    case ScrollHit_Thumb:
        return Hit_ScrollThumb;
    case ScrollHit_Above:
        return Hit_ScrollAbove;
    case ScrollHit_Below:
        return Hit_ScrollBelow;
    default:
        break;
    }

    if (SidebarAt(X, Y) >= 0)
    {
        return Hit_Sidebar;
    }

    int Item = m_ViewMode == ShellView_Table ? RowAt(X, Y) : TileAt(X, Y);
    return Item >= 0 ? Hit_Item : Hit_None;
}

int CShell64::SidebarAt(int X, int Y) const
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

void CShell64::SetViewMode(int View)
{
    if (View < 0 || View >= ShellView_Count || View == m_ViewMode)
    {
        return;
    }
    m_ViewMode = View;
    m_HoverTile = -1;
    m_HoverSidebar = -1;
    m_HoverHit = Hit_None;
    SetSearchFocus(false);
    BuildView();
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CShell64::SetSearchFocus(bool Focus)
{
    if (m_SearchFocused == Focus)
    {
        return;
    }
    m_SearchFocused = Focus;
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CShell64::ClearSearch(void)
{
    m_SearchText.clear();
    m_Caret = 0;
    m_ScrollY = 0;
    BuildView();
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CShell64::SelectCursor(int Index)
{
    size_t Count = m_ViewMode == ShellView_Table ? m_Rows.size() : m_Tiles.size();
    if (Count == 0)
    {
        return;
    }

    int Clamped = ShellMax(0, ShellMin(Index, (int)Count - 1));
    int OldCursor = m_Cursor;
    m_Cursor = Clamped;
    if (m_Cursor < (int)m_VisibleRoms.size())
    {
        m_SelectedRom = m_VisibleRoms[m_Cursor];
    }

    RECT Rect = m_ViewMode == ShellView_Table ? m_Rows[m_Cursor].Rect : m_Tiles[m_Cursor].Rect;

    RECT Client = {0, 0, m_ClientWidth, m_ClientHeight};
    RECT Content = ContentRect(Client);
    if (Rect.top < Content.top)
    {
        ScrollTo(m_ScrollY + Rect.top - Content.top);
    }
    else if (Rect.bottom > Content.bottom)
    {
        ScrollTo(m_ScrollY + Rect.bottom - Content.bottom);
    }

    if (OldCursor != m_Cursor && m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CShell64::MoveCursor(int Delta)
{
    SelectCursor(m_Cursor + Delta);
}

std::string CShell64::SelectedRomPath(void) const
{
    if (m_Cursor < 0 || m_Cursor >= (int)m_VisibleRoms.size())
    {
        return std::string();
    }
    const CRomList::ROM_INFO * Info = m_RomBrowser.RomInfo(m_VisibleRoms[m_Cursor]);
    return Info != nullptr ? std::string(Info->szFullFileName) : std::string();
}

void CShell64::LaunchSelected(void)
{
    SetSearchFocus(false);
    if (m_Cursor < 0 || m_Cursor >= (int)m_VisibleRoms.size())
    {
        return;
    }
    m_RomBrowser.LaunchRom(m_VisibleRoms[m_Cursor]);
}

void CShell64::OnChar(WPARAM wParam)
{
    if (!m_SearchFocused || wParam < 32)
    {
        return;
    }

    if (m_Caret > m_SearchText.length())
    {
        m_Caret = m_SearchText.length();
    }
    m_SearchText.insert(m_Caret, 1, (wchar_t)wParam);
    m_Caret++;
    m_ScrollY = 0;
    BuildView();
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CShell64::OnKeyDown(WPARAM wParam)
{
    if (m_SearchFocused)
    {
        switch (wParam)
        {
        case VK_ESCAPE:
            ClearSearch();
            SetSearchFocus(false);
            break;
        case VK_BACK:
            if (m_Caret > 0)
            {
                m_Caret--;
                m_SearchText.erase(m_Caret, 1);
                m_ScrollY = 0;
                BuildView();
                if (m_hWnd != nullptr)
                {
                    InvalidateRect(m_hWnd, nullptr, TRUE);
                }
            }
            break;
        case VK_LEFT:
            if (m_Caret > 0)
            {
                m_Caret--;
                InvalidateRect(m_hWnd, nullptr, TRUE);
            }
            break;
        case VK_RIGHT:
            if (m_Caret < m_SearchText.length())
            {
                m_Caret++;
                InvalidateRect(m_hWnd, nullptr, TRUE);
            }
            break;
        case VK_HOME:
            m_Caret = 0;
            InvalidateRect(m_hWnd, nullptr, TRUE);
            break;
        case VK_END:
            m_Caret = m_SearchText.length();
            InvalidateRect(m_hWnd, nullptr, TRUE);
            break;
        case VK_RETURN:
            SetSearchFocus(false);
            LaunchSelected();
            break;
        case VK_TAB:
            SetViewMode(m_ViewMode == ShellView_Table ? ShellView_Grid : ShellView_Table);
            break;
        default:
            break;
        }
        return;
    }

    size_t Count = m_VisibleRoms.size();
    switch (wParam)
    {
    case VK_TAB:
        SetViewMode(m_ViewMode == ShellView_Table ? ShellView_Grid : ShellView_Table);
        break;
    case VK_OEM_2:
        m_Caret = m_SearchText.length();
        SetSearchFocus(true);
        break;
    case VK_LEFT:
        MoveCursor(-1);
        break;
    case VK_RIGHT:
        MoveCursor(1);
        break;
    case VK_UP:
        MoveCursor(m_ViewMode == ShellView_Table ? -1 : -ShellMax(1, TileColumns()));
        break;
    case VK_DOWN:
        MoveCursor(m_ViewMode == ShellView_Table ? 1 : ShellMax(1, TileColumns()));
        break;
    case VK_HOME:
        SelectCursor(0);
        break;
    case VK_END:
        SelectCursor((int)Count - 1);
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

void CShell64::OnMouseMove(int X, int Y)
{
    if (m_DraggingThumb)
    {
        RECT Client;
        GetClientRect(m_hWnd, &Client);
        RECT Track = ScrollBarTrack(Client);
        RECT Thumb = ScrollBarThumb(Client);
        int Travel = (Track.bottom - Track.top) - (Thumb.bottom - Thumb.top);
        int Max = m_ContentHeight - m_ClientHeight;
        if (Travel > 0 && Max > 0)
        {
            ScrollTo(m_DragStartScroll + (Y - m_DragStartY) * Max / Travel);
        }
        return;
    }

    RECT Client = {0, 0, m_ClientWidth, m_ClientHeight};
    SHELL_HIT Hit = HitTest(X, Y, Client);
    int Item = Hit == Hit_Item ? (m_ViewMode == ShellView_Table ? RowAt(X, Y) : TileAt(X, Y)) : -1;
    int SidebarItem = Hit == Hit_Sidebar ? SidebarAt(X, Y) : -1;
    if (Hit != m_HoverHit || Item != m_HoverTile || SidebarItem != m_HoverSidebar)
    {
        m_HoverHit = Hit;
        m_HoverTile = Item;
        m_HoverSidebar = SidebarItem;
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CShell64::OnMouseDown(int X, int Y, bool DoubleClick)
{
    SetFocus(m_hWnd);

    RECT Client = {0, 0, m_ClientWidth, m_ClientHeight};
    SHELL_HIT Hit = HitTest(X, Y, Client);

    switch (Hit)
    {
    case Hit_Search:
        m_Caret = m_SearchText.length();
        SetSearchFocus(true);
        return;
    case Hit_SearchClear:
        ClearSearch();
        SetSearchFocus(true);
        return;
    case Hit_ViewTable:
        SetViewMode(ShellView_Table);
        return;
    case Hit_ViewGrid:
        SetViewMode(ShellView_Grid);
        return;
    case Hit_ScrollThumb:
    case Hit_ScrollAbove:
    case Hit_ScrollBelow:
    {
        int ScrollHit = ScrollBarHitTest(X, Y, Client);
        if (ScrollHit == ScrollHit_Thumb)
        {
            m_DraggingThumb = true;
            m_DragStartY = Y;
            m_DragStartScroll = m_ScrollY;
            SetCapture(m_hWnd);
        }
        else
        {
            RECT Content = ContentRect(Client);
            int Page = ShellMax(1, (int)(Content.bottom - Content.top));
            ScrollTo(m_ScrollY + (ScrollHit == ScrollHit_Above ? -Page : Page));
        }
        return;
    }
    case Hit_Sidebar:
    {
        int SidebarItem = SidebarAt(X, Y);
        if (SidebarItem >= 0)
        {
            m_RecentOnly = SidebarItem == Sidebar_Recent;
            m_Cursor = 0;
            m_ScrollY = 0;
            SetSearchFocus(false);
            BuildView();
            InvalidateRect(m_hWnd, nullptr, TRUE);
        }
        return;
    }
    case Hit_Item:
    {
        int Item = m_ViewMode == ShellView_Table ? RowAt(X, Y) : TileAt(X, Y);
        if (Item >= 0)
        {
            SetSearchFocus(false);
            SelectCursor(Item);
            if (DoubleClick)
            {
                LaunchSelected();
            }
        }
        return;
    }
    default:
        if (m_SearchFocused)
        {
            SetSearchFocus(false);
        }
        return;
    }
}

void CShell64::OnRightClick(int X, int Y)
{
    RECT Client = {0, 0, m_ClientWidth, m_ClientHeight};
    int Item = -1;
    if (HitTest(X, Y, Client) == Hit_Item)
    {
        Item = m_ViewMode == ShellView_Table ? RowAt(X, Y) : TileAt(X, Y);
        if (Item >= 0)
        {
            SetSearchFocus(false);
            SelectCursor(Item);
        }
    }

    HMENU Menu = ::LoadMenu(::GetModuleHandle(nullptr), MAKEINTRESOURCE(IDR_POPUP));
    if (Menu == nullptr)
    {
        return;
    }
    HMENU Popup = ::GetSubMenu(Menu, 0);
    if (Popup == nullptr)
    {
        ::DestroyMenu(Menu);
        return;
    }

    if (Item < 0)
    {
        // Without a ROM only the two global entries remain.
        const int GlobalOnly[] = {11, 10, 9, 8, 7, 6, 5, 2, 1, 0};
        for (size_t i = 0; i < _countof(GlobalOnly); i++)
        {
            ::DeleteMenu(Popup, GlobalOnly[i], MF_BYPOSITION);
        }
    }
    else
    {
        const bool inBasicMode = g_Settings->LoadBool(UserInterface_BasicMode) != 0;
        const bool CheatsRemembered = !inBasicMode && g_Settings->LoadBool(Setting_RememberCheats) != 0;
        const bool Enhancement = !inBasicMode && g_Settings->LoadBool(Setting_Enhancement) != 0;

        if (!Enhancement)
        {
            ::DeleteMenu(Popup, 11, MF_BYPOSITION);
        }
        if (!CheatsRemembered)
        {
            ::DeleteMenu(Popup, 10, MF_BYPOSITION);
        }
        if (inBasicMode)
        {
            ::DeleteMenu(Popup, 9, MF_BYPOSITION);
        }
        if (inBasicMode && !CheatsRemembered)
        {
            ::DeleteMenu(Popup, 8, MF_BYPOSITION);
        }

        ::DeleteMenu(Popup, 7, MF_BYPOSITION);
        if (!inBasicMode && g_Plugins != nullptr && g_Plugins->Gfx() != nullptr && g_Plugins->Gfx()->GetRomBrowserMenu != nullptr)
        {
            HMENU GfxMenu = (HMENU)g_Plugins->Gfx()->GetRomBrowserMenu();
            if (GfxMenu != nullptr)
            {
                ::InsertMenu(Popup, 7, MF_POPUP | MF_BYPOSITION, (UINT_PTR)GfxMenu, wGS(POPUP_GFX_PLUGIN).c_str());
            }
        }

        if (IsDiskRomPath(SelectedRomPath()))
        {
            ::DeleteMenu(Popup, 1, MF_BYPOSITION);
        }
    }

    std::deque<std::wstring> MenuLabels;
    ThemePopupMenuItems(Menu, MenuLabels);
    Shell64Theme::ThemePopupMenu(Menu);

    POINT Screen = {X, Y};
    ::ClientToScreen(m_hWnd, &Screen);
    ::TrackPopupMenu(Popup, TPM_RIGHTBUTTON | TPM_LEFTALIGN, Screen.x, Screen.y, 0, m_Parent, nullptr);
    ::DestroyMenu(Menu);
}

void CShell64::OnMouseUp(void)
{
    if (!m_DraggingThumb)
    {
        return;
    }
    m_DraggingThumb = false;
    if (GetCapture() == m_hWnd)
    {
        ReleaseCapture();
    }
    InvalidateRect(m_hWnd, nullptr, TRUE);
}

void CShell64::OnMouseWheel(int Delta)
{
    int Step = Scaled(90, ShellScale());
    ScrollTo(m_ScrollY - (Delta / 120) * Step);
}

void CShell64::OnTimer(void)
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
    if (Pressed & XINPUT_GAMEPAD_Y)
    {
        SetViewMode(m_ViewMode == ShellView_Table ? ShellView_Grid : ShellView_Table);
    }
    if (Pressed & XINPUT_GAMEPAD_BACK)
    {
        if (!m_SearchText.empty())
        {
            ClearSearch();
            SetSearchFocus(false);
        }
    }
    if (Pressed & XINPUT_GAMEPAD_B)
    {
        m_Caret = m_SearchText.length();
        SetSearchFocus(!m_SearchFocused);
    }
}

std::string CShell64::CoversDirectory(void) const
{
    CPath CoversPath(g_Settings->LoadStringVal(SupportFile_SettingsDirectory).c_str());
    CoversPath.AppendDirectory("Covers");
    std::string CoversDir = CoversPath;
    if (!CoversDir.empty() && CoversDir[CoversDir.length() - 1] != '\\')
    {
        CoversDir += '\\';
    }
    return CoversDir;
}

void CShell64::BuildCoverIndex(void)
{
    m_CoverFiles.clear();
    m_CoverIndexBuilt = true;

    std::string CoversDir = CoversDirectory();
    WIN32_FIND_DATAA FindData;
    memset(&FindData, 0, sizeof(FindData));
    HANDLE Find = FindFirstFileA((CoversDir + "*.png").c_str(), &FindData);
    if (Find == INVALID_HANDLE_VALUE)
    {
        return;
    }

    do
    {
        if ((FindData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
        {
            continue;
        }
        std::string FileName = FindData.cFileName;
        std::string Stem = FileName;
        size_t Dot = Stem.find_last_of('.');
        if (Dot != std::string::npos)
        {
            Stem.erase(Dot);
        }
        AddCoverIndexKeys(m_CoverFiles, FileName, Stem);
    } while (FindNextFileA(Find, &FindData) != 0);

    FindClose(Find);
}

HBITMAP CShell64::LoadCover(const CRomList::ROM_INFO * Info)
{
    if (Info == nullptr)
    {
        return nullptr;
    }

    std::string FullFileName = Info->szFullFileName != nullptr ? Info->szFullFileName : "";
    std::string Base = FullFileName;
    size_t Slash = Base.find_last_of("\\/");
    if (Slash != std::string::npos)
    {
        Base = Base.substr(Slash + 1);
    }
    size_t Dot = Base.find_last_of('.');
    if (Dot != std::string::npos)
    {
        Base.erase(Dot);
    }

    std::string CacheKey = (Info->CartID[0] != 0) ? Info->CartID : Base;
    if (CacheKey.empty())
    {
        CacheKey = Base;
    }
    if (CacheKey.empty())
    {
        return nullptr;
    }

    COVER_MAP::iterator Cached = m_Covers.find(CacheKey);
    if (Cached != m_Covers.end())
    {
        return Cached->second;
    }
    if (!m_CoverIndexBuilt)
    {
        BuildCoverIndex();
    }

    std::vector<std::string> Keys;
    AddCoverKey(Keys, Info->CartID);
    AddCoverKey(Keys, Base);
    const char * GoodName = Info->GoodName;
    if (GoodName == nullptr || GoodName[0] == 0 || strcmp(GoodName, "#340#") == 0)
    {
        GoodName = Info->FileName;
    }
    AddCoverKey(Keys, GoodName != nullptr ? GoodName : "");
    AddCoverKey(Keys, Info->Name);
    AddCoverKey(Keys, Info->InternalName);
    AddCoverKey(Keys, Info->FileName);

    std::string CoversDir = CoversDirectory();
    std::vector<std::string> Candidates;
    for (size_t i = 0; i < Keys.size(); i++)
    {
        if (!Keys[i].empty())
        {
            Candidates.push_back(CoversDir + Keys[i] + ".png");
        }

        std::vector<std::string> CoverKeys = CoverNameKeys(Keys[i]);
        for (size_t k = 0; k < CoverKeys.size(); k++)
        {
            COVER_INDEX::iterator Found = m_CoverFiles.find(CoverKeys[k]);
            if (Found != m_CoverFiles.end())
            {
                Candidates.push_back(CoversDir + Found->second);
                break;
            }
            std::string Sorted = SortedCoverKey(CoverKeys[k]);
            Found = m_CoverFiles.find(Sorted);
            if (Found != m_CoverFiles.end())
            {
                Candidates.push_back(CoversDir + Found->second);
                break;
            }
        }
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
        m_Covers.insert(COVER_MAP::value_type(CacheKey, nullptr));
        return nullptr;
    }

    size_t Width = 0, Height = 0;
    std::vector<uint8_t> Rgba;
    if (CN64Image::ReadPNG(&FileData[0], FileData.size(), &Width, &Height, Rgba) != N64IMG_OK ||
        Width == 0 || Height == 0 || Rgba.size() < Width * Height * 4)
    {
        m_Covers.insert(COVER_MAP::value_type(CacheKey, nullptr));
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
        m_Covers.insert(COVER_MAP::value_type(CacheKey, nullptr));
        return nullptr;
    }

    // Many cover packs store transparent pixels with arbitrary RGB values
    // (often green). Blend onto the shell surface instead of forcing alpha
    // to 255, otherwise those pixels show up as solid green.
    const uint8_t BackR = 0x13;
    const uint8_t BackG = 0x15;
    const uint8_t BackB = 0x18;

    uint8_t * Dst = (uint8_t *)Bits;
    for (size_t i = 0; i < Width * Height; i++)
    {
        const uint8_t * Src = &Rgba[i * 4];
        uint8_t Alpha = Src[3];
        // Transparent pixels often carry arbitrary green RGB values; discard
        // very low alpha so it cannot bleed into the edges as a green halo.
        if (Alpha < 24)
        {
            Alpha = 0;
        }
        Dst[i * 4 + 0] = (uint8_t)((Src[2] * Alpha + BackB * (255 - Alpha)) / 255);
        Dst[i * 4 + 1] = (uint8_t)((Src[1] * Alpha + BackG * (255 - Alpha)) / 255);
        Dst[i * 4 + 2] = (uint8_t)((Src[0] * Alpha + BackR * (255 - Alpha)) / 255);
        Dst[i * 4 + 3] = 255;
    }

    m_Covers.insert(COVER_MAP::value_type(CacheKey, Bitmap));
    return Bitmap;
}

void CShell64::ReleaseCovers(void)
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

LRESULT CALLBACK CShell64::WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CShell64 * Shell = (CShell64 *)GetWindowLongPtr(hWnd, GWLP_USERDATA);

    switch (uMsg)
    {
    case WM_CREATE:
    {
        LPCREATESTRUCT CreateStruct = (LPCREATESTRUCT)lParam;
        Shell = (CShell64 *)CreateStruct->lpCreateParams;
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
    case WM_KILLFOCUS:
        if (Shell != nullptr)
        {
            Shell->SetSearchFocus(false);
        }
        return 0;
    case WM_KEYDOWN:
        if (Shell != nullptr)
        {
            Shell->OnKeyDown(wParam);
        }
        return 0;
    case WM_CHAR:
        if (Shell != nullptr)
        {
            Shell->OnChar(wParam);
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
    case WM_LBUTTONUP:
        if (Shell != nullptr)
        {
            Shell->OnMouseUp();
        }
        return 0;
    case WM_RBUTTONUP:
        if (Shell != nullptr)
        {
            Shell->OnRightClick(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        }
        return 0;
    case WM_CAPTURECHANGED:
        if (Shell != nullptr)
        {
            Shell->OnMouseUp();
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
