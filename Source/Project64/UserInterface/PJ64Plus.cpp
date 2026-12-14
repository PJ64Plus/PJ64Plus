#include "stdafx.h"

#include "../Settings/UISettings.h"
#include "Debugger/ScriptAPI/N64Image.h"
#include "MainWindow.h"
#include "PJ64Plus.h"
#include "RomBrowser.h"
#include "ThemeColors.h"
#include <Project64-core/N64System/PlayTime.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <commctrl.h>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <deque>
#include <fstream>

namespace
{
const wchar_t SHELL_CLASS_NAME[] = L"Project64PJ64Plus";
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
const UINT_PTR HINT_TIMER_ID = 2;
const UINT_PTR REBUILD_TIMER_ID = 3;
const UINT HINT_DELAY_MS = 1000;
const DWORD REBUILD_SUMMARY_MS = 4000;

const int ShellLogoLeft = 24;
// Icons\pj64plus_header.png is 1024x256, so the shell draws it at 4:1.
const int ShellLogoWidth = 256;
const int ShellLogoHeight = 64;

// Mirror of the private CPJ64Plus region/column enums for file-local helpers.
const int RegionAll = 0;
const int RegionEU = 1;
const int RegionUSA = 2;
const int RegionJapan = 3;
const int RegionCount = 4;

// Visual order of the region filter segments (ALL stays first).
const int ShellRegionOrder[RegionCount] = {RegionAll, RegionUSA, RegionEU, RegionJapan};

// Column indices for the file-local sort helpers; keep in sync with CPJ64Plus::Column_*.
const int ColumnGame = 0;
const int ColumnVersion = 1;
const int ColumnRegion = 2;
const int ColumnPlayTime = 3;
const int ColumnGenre = 4;
const int ColumnPlayers = 5;
const int ColumnStatus = 6;
const int ColumnID = 7;
const int ColumnFile = 8;
const int ColumnFavorite = 9;

// Cover thumbnails are generated once and cached on disk. The source PNGs are
// never modified; this is only an in-memory/persisted preview at a size large
// enough for the biggest grid tile at 200% DPI.
const UINT WM_COVER_READY = WM_APP + 1;
const int CoverThumbMaxWidth = 400;
const int CoverThumbMaxHeight = 250;
const uint32_t CoverCacheVersion = 6;
const char CoverCacheMagic[8] = {'P', '6', '4', 'T', 'H', 'M', 'B', '1'};

// Covers live in Config\Covers\<style>. Both folders sit next to each other so
// switching styles never touches the files on disk.
const char * CoverFolderNames[] = {"title_covers", "box_covers"};
const char * CoverCacheSuffixes[] = {"title", "box"};

void PutCacheU32(std::vector<uint8_t> & Data, uint32_t Value)
{
    Data.push_back((uint8_t)(Value & 0xFF));
    Data.push_back((uint8_t)((Value >> 8) & 0xFF));
    Data.push_back((uint8_t)((Value >> 16) & 0xFF));
    Data.push_back((uint8_t)((Value >> 24) & 0xFF));
}

bool GetCacheU32(const std::vector<uint8_t> & Data, size_t & Pos, uint32_t & Value)
{
    if (Pos + 4 > Data.size())
    {
        return false;
    }
    Value = (uint32_t)Data[Pos] | ((uint32_t)Data[Pos + 1] << 8) | ((uint32_t)Data[Pos + 2] << 16) |
            ((uint32_t)Data[Pos + 3] << 24);
    Pos += 4;
    return true;
}

HBITMAP CreateThumbBitmap(const std::vector<uint8_t> & Bytes, int Width, int Height)
{
    if (Bytes.size() < (size_t)Width * Height * 4 || Width <= 0 || Height <= 0)
    {
        return nullptr;
    }

    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = Width;
    bi.bmiHeader.biHeight = -Height;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    HDC ScreenDC = GetDC(nullptr);
    void * Bits = nullptr;
    HBITMAP Bitmap = CreateDIBSection(ScreenDC, &bi, DIB_RGB_COLORS, &Bits, nullptr, 0);
    ReleaseDC(nullptr, ScreenDC);
    if (Bitmap == nullptr || Bits == nullptr)
    {
        if (Bitmap != nullptr)
        {
            DeleteObject(Bitmap);
        }
        return nullptr;
    }
    memcpy(Bits, &Bytes[0], (size_t)Width * Height * 4);
    return Bitmap;
}

bool ReadBitmapBytes(HBITMAP Bitmap, int Width, int Height, std::vector<uint8_t> & Bytes)
{
    if (Bitmap == nullptr || Width <= 0 || Height <= 0)
    {
        return false;
    }

    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = Width;
    bi.bmiHeader.biHeight = -Height;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    Bytes.assign((size_t)Width * Height * 4, 0);
    HDC ScreenDC = GetDC(nullptr);
    int Lines = GetDIBits(ScreenDC, Bitmap, 0, (UINT)Height, &Bytes[0], &bi, DIB_RGB_COLORS);
    ReleaseDC(nullptr, ScreenDC);
    return Lines == Height;
}

// Decode, alpha-blend and box-filter down to the preview size in one pass.
// This replaces a full-size 2500x1042 DIB (~10 MB) with a ~400x167 DIB (~260 KB).
bool MakeCoverThumb(const std::vector<uint8_t> & Png, std::vector<uint8_t> & Bytes, int & Width,
                    int & Height)
{
    size_t SourceWidth = 0, SourceHeight = 0;
    std::vector<uint8_t> Rgba;
    if (CN64Image::ReadPNG((uint8_t *)Png.data(), Png.size(), &SourceWidth, &SourceHeight, Rgba) !=
            N64IMG_OK ||
        SourceWidth == 0 || SourceHeight == 0 ||
        Rgba.size() < SourceWidth * SourceHeight * 4)
    {
        return false;
    }

    float FitWidth = (float)CoverThumbMaxWidth / (float)SourceWidth;
    float FitHeight = (float)CoverThumbMaxHeight / (float)SourceHeight;
    float Fit = FitWidth < FitHeight ? FitWidth : FitHeight;
    Width = (int)(SourceWidth * Fit + 0.5f);
    Height = (int)(SourceHeight * Fit + 0.5f);
    if (Width < 1)
    {
        Width = 1;
    }
    if (Height < 1)
    {
        Height = 1;
    }
    Bytes.assign((size_t)Width * Height * 4, 0);
    uint8_t * Dst = &Bytes[0];

    const int BackR = 0x13;
    const int BackG = 0x15;
    const int BackB = 0x18;
    for (int y = 0; y < Height; y++)
    {
        int Y0 = y * (int)SourceHeight / Height;
        int Y1 = (y + 1) * (int)SourceHeight / Height;
        if (Y1 <= Y0)
        {
            Y1 = Y0 + 1;
        }
        for (int x = 0; x < Width; x++)
        {
            int X0 = x * (int)SourceWidth / Width;
            int X1 = (x + 1) * (int)SourceWidth / Width;
            if (X1 <= X0)
            {
                X1 = X0 + 1;
            }
            uint64_t SumR = 0, SumG = 0, SumB = 0;
            uint64_t Count = 0;
            for (int sy = Y0; sy < Y1; sy++)
            {
                const uint8_t * Src = &Rgba[(sy * SourceWidth + X0) * 4];
                for (int sx = X0; sx < X1; sx++)
                {
                    // Blend each source pixel exactly like the previous
                    // full-size path did, then average the composited result.
                    // Averaging alpha first shifted the colour of translucent
                    // artwork; this keeps the original per-pixel colours.
                    uint8_t Alpha = Src[3];
                    if (Alpha < 24)
                    {
                        Alpha = 0;
                    }
                    SumR += (Src[0] * Alpha + BackR * (255 - Alpha)) / 255;
                    SumG += (Src[1] * Alpha + BackG * (255 - Alpha)) / 255;
                    SumB += (Src[2] * Alpha + BackB * (255 - Alpha)) / 255;
                    Src += 4;
                    Count++;
                }
            }
            uint8_t * Out = &Dst[(y * Width + x) * 4];
            Out[0] = (uint8_t)(SumB / Count);
            Out[1] = (uint8_t)(SumG / Count);
            Out[2] = (uint8_t)(SumR / Count);
            Out[3] = 255;
        }
    }
    return true;
}

HICON LoadShellIcon(UINT ResourceId, int Size)
{
    HICON Icon = (HICON)::LoadImage(GetModuleHandle(nullptr), MAKEINTRESOURCE(ResourceId), IMAGE_ICON, Size, Size, LR_DEFAULTCOLOR);
    if (Icon == nullptr)
    {
        Icon = (HICON)::LoadImage(GetModuleHandle(nullptr), MAKEINTRESOURCE(ResourceId), IMAGE_ICON, 0, 0, LR_DEFAULTCOLOR | LR_DEFAULTSIZE);
    }
    return Icon;
}

HANDLE LoadShellFontResource(UINT ResourceId)
{
    HINSTANCE Module = GetModuleHandle(nullptr);
    HRSRC Resource = FindResource(Module, MAKEINTRESOURCE(ResourceId), RT_RCDATA);
    if (Resource == nullptr)
    {
        return nullptr;
    }

    HGLOBAL Data = LoadResource(Module, Resource);
    if (Data == nullptr)
    {
        return nullptr;
    }

    void * FontData = LockResource(Data);
    DWORD Size = SizeofResource(Module, Resource);
    if (FontData == nullptr || Size == 0)
    {
        return nullptr;
    }

    DWORD FontCount = 0;
    return AddFontMemResourceEx(FontData, Size, nullptr, &FontCount);
}

bool ShellPlayFontLoaded = false;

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
COLORREF ShellColor_Selection(void)
{
    return RGB(0x20, 0x2B, 0x34);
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

int Scaled(int Value, float Scale)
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
    int UseWeight = Weight;

    if (ShellPlayFontLoaded || FontFaceAvailable(L"Play"))
    {
        Face = L"Play";
        // Play ships only Regular and Bold; map the theme's semibold to bold.
        if (Weight >= FW_SEMIBOLD)
        {
            UseWeight = FW_BOLD;
        }
    }
    else if (Weight >= FW_SEMIBOLD)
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

    return CreateFontW(-Height, 0, 0, 0, UseWeight, FALSE, FALSE, FALSE,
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

std::string CollapseRepeatedWords(const std::string & Value)
{
    std::string Result;
    size_t Start = 0;
    while (Start < Value.length())
    {
        size_t End = Value.find(' ', Start);
        if (End == std::string::npos)
        {
            End = Value.length();
        }
        std::string Word = Value.substr(Start, End - Start);
        if (!Word.empty())
        {
            size_t LastSpace = Result.find_last_of(' ');
            std::string Previous = LastSpace == std::string::npos ? Result : Result.substr(LastSpace + 1);
            if (Previous != Word)
            {
                if (!Result.empty())
                {
                    Result += ' ';
                }
                Result += Word;
            }
        }
        Start = End + 1;
    }
    return Result;
}

std::vector<std::string> CoverNameKeys(const std::string & Value)
{
    std::vector<std::string> Keys;
    std::string Primary = NormalizeCoverName(Value);
    AddCoverKey(Keys, Primary);

    // Cover packs keep both "The" pieces ("Legend of Zelda, The - The Sealed
    // Palace"); ROM filenames often drop one. Treat repeated words as aliases.
    AddCoverKey(Keys, CollapseRepeatedWords(Primary));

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
    AddCoverKey(Keys, CollapseRepeatedWords(WithoutNumber));

    const char * LeadingThe = "the ";
    if (WithoutNumber.compare(0, strlen(LeadingThe), LeadingThe) == 0)
    {
        std::string WithoutLeadingThe = WithoutNumber.substr(strlen(LeadingThe));
        AddCoverKey(Keys, WithoutLeadingThe);
        AddCoverKey(Keys, CollapseRepeatedWords(WithoutLeadingThe));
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

// Only whole parenthesised tokens count, so "(Extra)" never reads as region/version data.
std::vector<std::string> ParenTokens(const char * Text)
{
    std::vector<std::string> Tokens;
    if (Text == nullptr)
    {
        return Tokens;
    }
    size_t Length = strlen(Text);
    for (size_t i = 0; i < Length; i++)
    {
        if (Text[i] != '(')
        {
            continue;
        }
        size_t End = i + 1;
        while (End < Length && Text[End] != ')')
        {
            End++;
        }
        if (End < Length && End > i + 1)
        {
            Tokens.push_back(std::string(Text + i + 1, End - i - 1));
        }
        i = End;
    }
    return Tokens;
}

std::string RomVersionText(const CRomList::ROM_INFO * Info)
{
    if (Info == nullptr)
    {
        return "\xE2\x80\x94";
    }

    std::vector<std::string> Tokens;
    const char * Sources[] = {Info->FileName, Info->GoodName, Info->Name};
    for (size_t i = 0; i < sizeof(Sources) / sizeof(Sources[0]); i++)
    {
        std::vector<std::string> Found = ParenTokens(Sources[i]);
        Tokens.insert(Tokens.end(), Found.begin(), Found.end());
    }

    std::string Version;
    bool Ambiguous = false;
    for (size_t i = 0; i < Tokens.size(); i++)
    {
        std::string Token = LowerAscii(Tokens[i]);
        if (Token == "v1.0" || Token == "v1.1" || Token == "v1.2")
        {
            std::string Candidate = Token.substr(1);
            if (!Version.empty() && Version != Candidate)
            {
                Ambiguous = true;
            }
            Version = Candidate;
        }
    }
    if (Ambiguous)
    {
        Version = "?";
    }
    if (Version.empty())
    {
        if (Info->Version == 0xFF)
        {
            Version = "\xE2\x80\x94";
        }
        else if (Info->Version <= 2)
        {
            Version = stdstr_f("1.%d", (int)Info->Version);
        }
        else
        {
            Version = Info->InternalName[0] != 0 ? "?" : "\xE2\x80\x94";
        }
    }

    // (M4)/(M5) are revision markers, never numeric versions. Keep the first one.
    std::string Revision;
    for (size_t i = 0; i < Tokens.size(); i++)
    {
        std::string Token = LowerAscii(Tokens[i]);
        if ((Token == "m4" || Token == "m5") && Revision.empty())
        {
            Revision = Token.substr(1);
        }
    }
    if (!Revision.empty())
    {
        if (Version == "\xE2\x80\x94")
        {
            Version = Revision;
        }
        else if (Version != "?")
        {
            Version += " " + Revision;
        }
    }
    if (Version.length() > 8)
    {
        Version = Version.substr(0, 8);
    }
    return Version;
}

int DetectRomRegion(const CRomList::ROM_INFO * Info)
{
    if (Info == nullptr)
    {
        return RegionCount;
    }

    const char * Sources[] = {Info->FileName, Info->GoodName, Info->Name};
    int FromName = RegionCount;
    bool Conflict = false;
    for (size_t s = 0; s < sizeof(Sources) / sizeof(Sources[0]); s++)
    {
        std::vector<std::string> Tokens = ParenTokens(Sources[s]);
        for (size_t i = 0; i < Tokens.size(); i++)
        {
            std::string Token = LowerAscii(Tokens[i]);
            int Region = RegionCount;
            if (Token == "e" || Token == "eu" || Token == "europe")
            {
                Region = RegionEU;
            }
            else if (Token == "u" || Token == "usa")
            {
                Region = RegionUSA;
            }
            else if (Token == "j" || Token == "japan")
            {
                Region = RegionJapan;
            }
            if (Region == RegionCount)
            {
                continue;
            }
            if (FromName != RegionCount && FromName != Region)
            {
                Conflict = true;
            }
            FromName = Region;
        }
        // The first source with a marker wins; later names are only a fallback.
        if (FromName != RegionCount)
        {
            break;
        }
    }
    if (Conflict)
    {
        return RegionCount;
    }
    if (FromName != RegionCount)
    {
        return FromName;
    }

    switch (Info->Country)
    {
    case 'P':
    case 'D':
    case 'F':
    case 'I':
    case 'S':
    case 'A':
    case 'V':
    case 'X':
    case 'Y':
        return RegionEU;
    case 'E':
    case 'N':
        return RegionUSA;
    case 'J':
        return RegionJapan;
    default:
        return RegionCount;
    }
}

std::string RegionCodeText(int Region)
{
    switch (Region)
    {
    case RegionEU:
        return "EU";
    case RegionUSA:
        return "USA";
    case RegionJapan:
        return "JP";
    default:
        return "\xE2\x80\x94";
    }
}

std::string RegionNameText(int Region)
{
    switch (Region)
    {
    case RegionEU:
        return "Europe";
    case RegionUSA:
        return "USA";
    case RegionJapan:
        return "Japan";
    default:
        return "\xE2\x80\x94";
    }
}

// Map the ROM database's detailed genres onto a small set of display categories.
std::string GenreCategory(const char * Genre)
{
    if (Genre == nullptr || Genre[0] == 0)
    {
        return std::string();
    }

    std::string Key = LowerAscii(Genre);
    if (Key == "??" || Key == "unknown")
    {
        return std::string();
    }

    struct GENRE_CATEGORY
    {
        const char * Key;
        const char * Category;
    };
    static const GENRE_CATEGORY Categories[] = {
        {"action", "Action"},
        {"action-general", "Action"},
        {"battle", "Action"},
        {"flight-action", "Action"},
        {"action-adventure", "Adventure"},
        {"adventure", "Adventure"},
        {"board", "Board Game"},
        {"board game", "Board Game"},
        {"compilation", "Compilation"},
        {"fight-action", "Fighting"},
        {"fighting", "Fighting"},
        {"fighthing", "Fighting"},
        {"figthing", "Fighting"},
        {"wrestling", "Sports"},
        {"flight simulator", "Simulation"},
        {"flight-simulation", "Simulation"},
        {"growth simulation", "Simulation"},
        {"simulation", "Simulation"},
        {"miscellaneous (misc)", "Miscellaneous"},
        {"misc-puzzle", "Puzzle"},
        {"other", "Miscellaneous"},
        {"party", "Party"},
        {"platform", "Platformer"},
        {"puzzle", "Puzzle"},
        {"rpg", "RPG"},
        {"rt strategy", "Strategy"},
        {"strategy", "Strategy"},
        {"shooter fp", "Shooter"},
        {"shooter-editor", "Shooter"},
    };
    for (size_t i = 0; i < sizeof(Categories) / sizeof(Categories[0]); i++)
    {
        if (Key == Categories[i].Key)
        {
            return Categories[i].Category;
        }
    }

    if (Key.compare(0, 6, "racing") == 0)
    {
        return "Racing";
    }
    if (Key.compare(0, 5, "sport") == 0)
    {
        return "Sports";
    }
    if (Key.compare(0, 7, "shooter") == 0)
    {
        return "Shooter";
    }
    if (Key.compare(0, 5, "fight") == 0)
    {
        return "Fighting";
    }
    return std::string();
}

// Leading icon for a ROM's compatibility status.
UINT CompatibilityIcon(const char * Status)
{
    if (Status == nullptr)
    {
        return 0;
    }

    std::string Key = LowerAscii(Status);
    if (Key.empty() || Key == "unknown")
    {
        return IDI_CompatUnknown;
    }
    if (Key == "compatible")
    {
        return IDI_CompatOk;
    }
    if (Key.find("issue") != std::string::npos || Key.compare(0, 7, "problem") == 0)
    {
        return IDI_CompatIssue;
    }
    return IDI_CompatUnsupported;
}

// EU, USA, JP, unknown: the fixed order used by the Region sort key.
int RegionRank(int Region)
{
    switch (Region)
    {
    case RegionEU:
        return 0;
    case RegionUSA:
        return 1;
    case RegionJapan:
        return 2;
    default:
        return 3;
    }
}

// Region icon in the ROM list, reusing the same icons as the filter buttons.
UINT RegionIconResource(int Region)
{
    switch (Region)
    {
    case RegionEU:
        return IDI_RegionEU;
    case RegionUSA:
        return IDI_RegionUSA;
    case RegionJapan:
        return IDI_RegionJapan;
    default:
        return 0;
    }
}

void DrawRegionIcon(HDC hdc, int X, int Y, int Size, int Region)
{
    UINT ResourceId = RegionIconResource(Region);
    if (ResourceId != 0)
    {
        HICON Icon = LoadShellIcon(ResourceId, Size);
        if (Icon != nullptr)
        {
            DrawShellIcon(hdc, X, Y, Icon, Size);
            DestroyIcon(Icon);
            return;
        }
    }

    // Unknown region: keep the muted dash instead of a flag.
    HBRUSH Gray = CreateSolidBrush(ShellColor_Muted());
    RECT Dash = {X, Y + Size / 2 - 1, X + Size, Y + Size / 2 + 1};
    FillRect(hdc, &Dash, Gray);
    DeleteObject(Gray);
}

// Play time indicator, drawn to the left of the compatibility status icon.
void DrawPlayTimeIcon(HDC hdc, const RECT & Rect, int Size)
{
    if (Size <= 0)
    {
        return;
    }
    HICON Icon = LoadShellIcon(IDI_PlayTimeMuted, Size);
    if (Icon != nullptr)
    {
        DrawShellIcon(hdc, Rect.left, Rect.top, Icon, Size);
        DestroyIcon(Icon);
    }
}

// Draw a muted, single-line metadata line.
void DrawMetaLine(HDC hdc, RECT Rect, const std::wstring & Text)
{
    SetTextColor(hdc, ShellColor_Muted());
    DrawTextW(hdc, Text.c_str(), (int)Text.length(), &Rect,
              DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_WORD_ELLIPSIS);
}

std::string VersionSortKey(const CRomList::ROM_INFO * Info)
{
    std::string Text = RomVersionText(Info);
    int Group = 2;
    int Minor = 0;
    int Revision = 0;
    if (Text.length() >= 3 && Text[0] >= '1' && Text[0] <= '3' && Text[1] == '.')
    {
        Group = 0;
        Minor = Text[2] - '0';
        size_t Marker = Text.find('M');
        if (Marker != std::string::npos && Marker + 1 < Text.length())
        {
            Revision = Text[Marker + 1] - '0';
        }
    }
    else if (Text.length() >= 2 && Text[0] == 'M' && Text[1] >= '0' && Text[1] <= '9')
    {
        Group = 1;
        Revision = Text[1] - '0';
    }
    return stdstr_f("%d:%02d:%02d", Group, Minor, Revision);
}

uint64_t PlayTimeSeconds(const CRomList::ROM_INFO * Info)
{
    if (Info == nullptr || g_PlayTime == nullptr)
    {
        return 0;
    }
    std::string Ident = CPlayTime::Ident(Info->CRC1, Info->CRC2, Info->Country);
    return g_PlayTime->GetSeconds(Ident.c_str());
}

std::string SortKeyForColumn(const CRomList::ROM_INFO * Info, int Column)
{
    if (Info == nullptr)
    {
        return std::string();
    }
    switch (Column)
    {
    case ColumnGame:
        return SortTitle(Info);
    case ColumnPlayTime:
    {
        // Fixed-width keeps numeric order intact.
        return stdstr_f("%012llu", (unsigned long long)PlayTimeSeconds(Info));
    }
    case ColumnID:
        return LowerAscii(Info->CartID);
    case ColumnRegion:
        return std::string(1, (char)('0' + RegionRank(DetectRomRegion(Info))));
    case ColumnVersion:
        return VersionSortKey(Info);
    case ColumnStatus:
        return LowerAscii(Info->Status);
    case ColumnGenre:
        return LowerAscii(GenreCategory(Info->Genre));
    case ColumnPlayers:
    {
        // Fixed-width keeps numeric order intact (10 must not sort before 2).
        int Players = Info->Players > 0 ? Info->Players : 0;
        return stdstr_f("%05d", Players);
    }
    case ColumnFile:
        return LowerAscii(Info->FileName);
    default:
        return SortTitle(Info);
    }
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

CPJ64Plus::CPJ64Plus(CRomBrowser & RomBrowser, HWND Parent) :
    m_RomBrowser(RomBrowser),
    m_Parent(Parent),
    m_hWnd(nullptr),
    m_Section(Section_Library),
    m_ViewMode(ShellView_Grid),
    m_GridZoom(GridZoom_Compact),
    m_Cursor(0),
    m_SelectedRom(-1),
    m_HoverTile(-1),
    m_HoverSection(-1),
    m_HoverHit(Hit_None),
    m_HoverRegion(-1),
    m_HoverCoverStyle(-1),
    m_RegionFilter(ShellRegion_All),
    m_CoverStyle(CoverStyle_Title),
    m_SortColumn(Column_Game),
    m_SortAscending(true),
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
    m_SectionRects{},
    m_ViewTableRect{0, 0, 0, 0},
    m_ViewCompactRect{0, 0, 0, 0},
    m_ViewLargeRect{0, 0, 0, 0},
    m_RegionRect{0, 0, 0, 0},
    m_RegionSegments{},
    m_CoverRect{0, 0, 0, 0},
    m_CoverSegments{},
    m_HeaderRects{},
    m_HoverHintAnchor{0, 0, 0, 0},
    m_PendingHintAnchor{0, 0, 0, 0},
    m_TrackingMouseLeave(false),
    m_CoverIndexBuilt(false),
    m_CoverWakeEvent(nullptr),
    m_CoverThread(nullptr),
    m_CoverStop(false),
    m_CoverLoaderStarted(false),
    m_CoverCacheDirty(false),
    m_CoverGeneration(0),
    m_RebuildActive(false),
    m_RebuildFinished(false),
    m_RebuildTotal(0),
    m_RebuildQueued(0),
    m_RebuildDone(0),
    m_RebuildFound(0),
    m_RebuildFinishedTick(0),
    m_XInputModule(nullptr),
    m_XInputGetState(nullptr),
    m_PrevButtons(0),
    m_PollTimer(0),
    m_PlayRegular(nullptr),
    m_PlayBold(nullptr),
    m_TitleFont(nullptr),
    m_UiFont(nullptr),
    m_SmallFont(nullptr),
    m_TitleLineHeight(0),
    m_LogoBitmap(nullptr),
    m_LogoWidth(0),
    m_LogoHeight(0),
    m_BackgroundBrush(CreateSolidBrush(ShellColor_Background())),
    m_SurfaceBrush(CreateSolidBrush(ShellColor_Surface())),
    m_WellBrush(CreateSolidBrush(ShellColor_Well())),
    m_AccentBrush(CreateSolidBrush(ShellColor_Accent())),
    m_SelectionBrush(CreateSolidBrush(ShellColor_Selection())),
    m_BorderBrush(CreateSolidBrush(ShellColor_Border())),
    m_TextBrush(CreateSolidBrush(ShellColor_Text())),
    m_MutedTextBrush(CreateSolidBrush(ShellColor_Muted()))
{
    InitializeCriticalSection(&m_CoverLock);
    InitializeCriticalSection(&m_CacheLock);
    m_CoverWakeEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);

    float Scale = ShellScale();

    m_PlayRegular = LoadShellFontResource(IDR_FONT_PLAY_REGULAR);
    m_PlayBold = LoadShellFontResource(IDR_FONT_PLAY_BOLD);
    ShellPlayFontLoaded = m_PlayRegular != nullptr;

    m_TitleFont = CreateThemeFont(Scaled(20, Scale), FW_SEMIBOLD);
    m_UiFont = CreateThemeFont(Scaled(13, Scale), FW_NORMAL);
    m_SmallFont = CreateThemeFont(Scaled(11, Scale), FW_NORMAL);
    if (m_UiFont != nullptr)
    {
        HDC Screen = GetDC(nullptr);
        HGDIOBJ OldFont = SelectObject(Screen, m_UiFont);
        TEXTMETRICW Metrics = {0};
        GetTextMetricsW(Screen, &Metrics);
        m_TitleLineHeight = Metrics.tmHeight;
        SelectObject(Screen, OldFont);
        ReleaseDC(nullptr, Screen);
    }
    m_LogoBitmap = LoadShellLogo();

    m_ViewMode = (int)UISettingsLoadDword(UserInterface_ShellViewMode);
    if (m_ViewMode < 0 || m_ViewMode >= ShellView_Count)
    {
        m_ViewMode = ShellView_Grid;
    }

    m_GridZoom = (int)UISettingsLoadDword(UserInterface_ShellGridZoom);
    if (m_GridZoom < 0 || m_GridZoom >= GridZoom_Count)
    {
        m_GridZoom = GridZoom_Compact;
    }

    m_RegionFilter = (int)UISettingsLoadDword(UserInterface_ShellRegionFilter);
    if (m_RegionFilter < 0 || m_RegionFilter >= ShellRegion_Count)
    {
        m_RegionFilter = ShellRegion_All;
    }

    m_CoverStyle = (int)UISettingsLoadDword(UserInterface_ShellCoverStyle);
    if (m_CoverStyle < 0 || m_CoverStyle >= CoverStyle_Count)
    {
        m_CoverStyle = CoverStyle_Title;
    }

    m_Section = (int)UISettingsLoadDword(UserInterface_ShellSection);
    if (m_Section < 0 || m_Section >= Section_Count)
    {
        m_Section = Section_Library;
    }
    LoadFavorites();
}

CPJ64Plus::~CPJ64Plus(void)
{
    Destroy();
    StopCoverLoader();
    if (m_CoverWakeEvent != nullptr)
    {
        CloseHandle(m_CoverWakeEvent);
        m_CoverWakeEvent = nullptr;
    }
    DeleteCriticalSection(&m_CoverLock);
    DeleteCriticalSection(&m_CacheLock);
}

bool CPJ64Plus::RegisterShellClass(void)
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

bool CPJ64Plus::Create(void)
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
    StartCoverLoader();

    m_XInputModule = LoadLibraryW(L"xinput1_3.dll");
    if (m_XInputModule == nullptr)
    {
        m_XInputModule = LoadLibraryW(L"xinput9_1_0.dll");
    }
    if (m_XInputModule != nullptr)
    {
        m_XInputGetState = (PJ64PLUS_XINPUTGETSTATE)GetProcAddress(m_XInputModule, "XInputGetState");
    }
    if (m_XInputGetState != nullptr)
    {
        m_PollTimer = SetTimer(m_hWnd, XINPUT_TIMER_ID, 120, nullptr);
    }
    return true;
}

void CPJ64Plus::Destroy(void)
{
    StopCoverLoader();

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

    if (m_LogoBitmap)
    {
        DeleteObject(m_LogoBitmap);
        m_LogoBitmap = nullptr;
    }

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
    if (m_PlayRegular != nullptr)
    {
        RemoveFontMemResourceEx(m_PlayRegular);
        m_PlayRegular = nullptr;
    }
    if (m_PlayBold != nullptr)
    {
        RemoveFontMemResourceEx(m_PlayBold);
        m_PlayBold = nullptr;
    }
    ShellPlayFontLoaded = false;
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
    if (m_SelectionBrush)
    {
        DeleteObject(m_SelectionBrush);
        m_SelectionBrush = nullptr;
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

void CPJ64Plus::Show(bool ShowWindowFlag)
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

void CPJ64Plus::Refresh(void)
{
    EnterCriticalSection(&m_CoverLock);
    bool Rebuilding = m_RebuildActive;
    LeaveCriticalSection(&m_CoverLock);
    if (Rebuilding)
    {
        // An explicit rebuild already owns the queue; re-queueing failed
        // lookups here would count them twice and finish the bar too early.
        BuildView();
        if (m_hWnd != nullptr)
        {
            InvalidateRect(m_hWnd, nullptr, TRUE);
        }
        return;
    }

    // Rebuild the filename index and re-queue failed lookups so covers added
    // while the shell was hidden are picked up. Successful thumbnails stay
    // cached; throwing them away here made every show stutter again.
    m_CoverIndexBuilt = false;
    EnterCriticalSection(&m_CoverLock);
    for (COVER_MAP::iterator itr = m_Covers.begin(); itr != m_Covers.end();)
    {
        if (itr->second.Bitmap == nullptr)
        {
            m_Covers.erase(itr++);
            m_CoverCacheDirty = true;
        }
        else
        {
            ++itr;
        }
    }
    LeaveCriticalSection(&m_CoverLock);
    QueueAllCovers();
    BuildView();
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CPJ64Plus::RebuildCoverCache(void)
{
    // Called from Options > Rebuild Cover Cache. Drop the in-memory thumbnails
    // and both on-disk caches so the worker decodes the source PNGs again, then
    // queue everything back. Bumping the generation discards results that a
    // lookup still in flight was about to publish.
    SetSearchFocus(false);
    InterlockedIncrement(&m_CoverGeneration);
    if (m_hWnd != nullptr)
    {
        KillTimer(m_hWnd, REBUILD_TIMER_ID);
    }

    EnterCriticalSection(&m_CacheLock);
    for (int Style = 0; Style < CoverStyle_Count; Style++)
    {
        std::string FileName = CoverCacheFile(Style);
        DeleteFileA(FileName.c_str());
        DeleteFileA((FileName + ".tmp").c_str());
    }

    EnterCriticalSection(&m_CoverLock);
    for (COVER_MAP::iterator itr = m_Covers.begin(); itr != m_Covers.end(); itr++)
    {
        if (itr->second.Bitmap != nullptr)
        {
            DeleteObject(itr->second.Bitmap);
        }
    }
    m_Covers.clear();
    m_CoverRequests.clear();
    m_CoverCacheDirty = false;
    m_CoverIndexBuilt = false;

    m_RebuildActive = m_CoverLoaderStarted;
    m_RebuildFinished = false;
    m_RebuildTotal = (int)m_RomBrowser.RomInfoCount();
    m_RebuildQueued = 0;
    m_RebuildDone = 0;
    m_RebuildFound = 0;
    m_RebuildFinishedTick = 0;

    if (m_RebuildActive)
    {
        // QueueAllCovers re-enters m_CoverLock, which is recursive on the same
        // thread. Holding it here stops the worker from consuming requests until
        // the counters match the queue, so the bar starts at zero.
        QueueAllCovers();
        m_RebuildQueued = (int)m_CoverRequests.size();
    }
    LeaveCriticalSection(&m_CoverLock);
    LeaveCriticalSection(&m_CacheLock);

    if (!m_RebuildActive)
    {
        BuildView();
        if (m_hWnd != nullptr)
        {
            InvalidateRect(m_hWnd, nullptr, TRUE);
        }
        return;
    }

    if (m_RebuildQueued == 0)
    {
        // No cover files to look up: show the summary straight away.
        m_RebuildActive = false;
        m_RebuildFinished = true;
        m_RebuildFinishedTick = GetTickCount();
        if (m_hWnd != nullptr)
        {
            SetTimer(m_hWnd, REBUILD_TIMER_ID, 250, nullptr);
        }
    }

    BuildView();
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CPJ64Plus::Resize(int Width, int Height, int Top)
{
    m_ClientWidth = Width;
    m_ClientHeight = Height;
    if (m_hWnd != nullptr)
    {
        MoveWindow(m_hWnd, 0, Top, Width, Height, FALSE);
        OnSize(Width, Height);
    }
}

int CPJ64Plus::TopBarHeight(void) const
{
    return Scaled(120, ShellScale());
}

int CPJ64Plus::TileColumns(void) const
{
    float Scale = ShellScale();
    int TileWidth = Scaled(m_GridZoom == GridZoom_Large ? 315 : 210, Scale);
    int Gap = Scaled(18, Scale);
    int Margin = Scaled(24, Scale);
    int Available = m_ClientWidth - (Margin * 2);
    if (Available < TileWidth)
    {
        return 1;
    }
    return (Available + Gap) / (TileWidth + Gap);
}

int CPJ64Plus::TableHeaderHeight(void) const
{
    return Scaled(34, ShellScale());
}

int CPJ64Plus::TableRowHeight(void) const
{
    return Scaled(52, ShellScale());
}

RECT CPJ64Plus::ContentRect(const RECT & Client) const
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
    Content.left = Margin;
    Content.top = Top;
    Content.right = ShellMax(Content.left + 1, Client.right - Margin - Gutter);
    Content.bottom = ShellMax(Content.top + 1, Client.bottom - Margin);
    return Content;
}

void CPJ64Plus::ComputeColumnWidths(int Width, int Widths[Column_Count])
{
    float Scale = ShellScale();
    // Game is the widest column; the metadata columns stay compact. ID is
    // fixed because cart IDs are short. File absorbs the leftover space
    // between ID and Fav, so its icon can sit centred in that gap.
    const float Weights[Column_Count] = {0.46f, 0.07f, 0.07f, 0.08f, 0.085f, 0.06f, 0.08f, 0.00f, 0.00f, 0.00f};
    const int Minimums[Column_Count] = {Scaled(120, Scale), Scaled(44, Scale), Scaled(46, Scale), Scaled(58, Scale),
                                        Scaled(50, Scale), Scaled(40, Scale), Scaled(52, Scale), Scaled(52, Scale),
                                        Scaled(44, Scale), Scaled(44, Scale)};

    int FavoriteWidth = ShellMin(Minimums[ColumnFavorite], ShellMax(0, Width));
    int IdWidth = ShellMin(Minimums[ColumnID], ShellMax(0, Width - FavoriteWidth));
    int WeightedWidth = ShellMax(0, Width - FavoriteWidth - IdWidth);
    int Remaining = WeightedWidth;
    for (int i = 0; i < Column_Count; i++)
    {
        if (i == Column_ID || i == Column_File || i == Column_Favorite)
        {
            continue;
        }
        int ColumnWidth = (int)(WeightedWidth * Weights[i] + 0.5f);
        Widths[i] = ShellMax(Minimums[i], ColumnWidth);
        Remaining -= Widths[i];
    }
    // The File column takes whatever is left; on very narrow windows it may
    // borrow from the game column so the icon still has room.
    int FileWidth = ShellMax(0, Remaining);
    if (FileWidth < Minimums[ColumnFile])
    {
        int Deficit = Minimums[ColumnFile] - FileWidth;
        int Shrink = ShellMin(Deficit, ShellMax(0, Widths[Column_Game] - Minimums[Column_Game]));
        Widths[Column_Game] -= Shrink;
        FileWidth += Shrink;
    }
    Widths[Column_ID] = IdWidth;
    Widths[Column_File] = FileWidth;
    Widths[ColumnFavorite] = FavoriteWidth;
}

void CPJ64Plus::UpdateHeaderRects(const RECT & Client)
{
    RECT Content = ContentRect(Client);
    int Widths[Column_Count];
    ComputeColumnWidths(Content.right - Content.left, Widths);

    int Left = Content.left;
    for (int i = 0; i < Column_Count; i++)
    {
        m_HeaderRects[i].left = Left;
        m_HeaderRects[i].top = TopBarHeight();
        m_HeaderRects[i].right = Left + Widths[i];
        m_HeaderRects[i].bottom = m_HeaderRects[i].top + TableHeaderHeight();
        Left = m_HeaderRects[i].right;
    }
}

void CPJ64Plus::UpdateTopBarRects(const RECT & Client)
{
    float Scale = ShellScale();
    int Margin = Scaled(24, Scale);
    int Gap = Scaled(10, Scale);
    int Height = Scaled(30, Scale);
    int Top = Scaled(12, Scale);
    int ButtonWidth = Scaled(36, Scale);
    int SearchWidth = Scaled(220, Scale);
    // Extra breathing room between the view, cover, region and search controls.
    int GroupGap = Gap + Scaled(8, Scale);
    int SegmentWidths[ShellRegion_Count];
    int CoverWidths[CoverStyle_Count];
    int RegionWidth = 0;
    int CoverWidth = 0;
    // Region and cover filters are icon-only, so every segment is the same
    // size as the view buttons.
    for (int i = 0; i < ShellRegion_Count; i++)
    {
        SegmentWidths[i] = ButtonWidth;
        RegionWidth += SegmentWidths[i];
    }
    for (int i = 0; i < CoverStyle_Count; i++)
    {
        CoverWidths[i] = ButtonWidth;
        CoverWidth += CoverWidths[i];
    }

    int Right = Client.right - Margin;
    int TitleRight = Scaled(ShellLogoLeft + ShellLogoWidth, Scale) + Gap;
    int Available = Right - TitleRight;
    int Needed = ButtonWidth * 3 + RegionWidth + CoverWidth + SearchWidth + GroupGap * 3;
    if (Available < Needed)
    {
        SearchWidth = ShellMax(Scaled(90, Scale),
                               Available - ButtonWidth * 3 - RegionWidth - CoverWidth - GroupGap * 3);
        if (Right - ButtonWidth * 3 - RegionWidth - CoverWidth - GroupGap * 3 - SearchWidth < TitleRight)
        {
            ButtonWidth = Scaled(32, Scale);
            RegionWidth = 0;
            CoverWidth = 0;
            for (int i = 0; i < ShellRegion_Count; i++)
            {
                SegmentWidths[i] = ButtonWidth;
                RegionWidth += SegmentWidths[i];
            }
            for (int i = 0; i < CoverStyle_Count; i++)
            {
                CoverWidths[i] = ButtonWidth;
                CoverWidth += CoverWidths[i];
            }
        }
        // Narrow fallback: compress the segments instead of hiding the filter.
        int RegionSpace = Available - ButtonWidth * 3 - CoverWidth - SearchWidth - GroupGap * 3;
        if (RegionSpace < RegionWidth)
        {
            RegionSpace = ShellMax(Scaled(96, Scale), RegionSpace);
            int BaseWidth = RegionWidth;
            RegionWidth = 0;
            for (int i = 0; i < ShellRegion_Count; i++)
            {
                SegmentWidths[i] = ShellMax(Scaled(16, Scale), SegmentWidths[i] * RegionSpace / BaseWidth);
                RegionWidth += SegmentWidths[i];
            }
        }
        int CoverSpace = Available - ButtonWidth * 3 - RegionWidth - SearchWidth - GroupGap * 3;
        if (CoverSpace < CoverWidth)
        {
            CoverSpace = ShellMax(Scaled(40, Scale), CoverSpace);
            int BaseWidth = CoverWidth;
            CoverWidth = 0;
            for (int i = 0; i < CoverStyle_Count; i++)
            {
                CoverWidths[i] = ShellMax(Scaled(20, Scale), CoverWidths[i] * CoverSpace / BaseWidth);
                CoverWidth += CoverWidths[i];
            }
        }
    }

    m_SearchRect.left = Right - SearchWidth;
    m_SearchRect.top = Top;
    m_SearchRect.right = Right;
    m_SearchRect.bottom = Top + Height;

    m_RegionRect.left = m_SearchRect.left - GroupGap - RegionWidth;
    m_RegionRect.top = Top;
    m_RegionRect.right = m_RegionRect.left + RegionWidth;
    m_RegionRect.bottom = Top + Height;
    int SegmentLeft = m_RegionRect.left;
    for (int i = 0; i < ShellRegion_Count; i++)
    {
        m_RegionSegments[i].left = SegmentLeft;
        m_RegionSegments[i].top = Top;
        m_RegionSegments[i].right = i == ShellRegion_Count - 1 ? m_RegionRect.right : SegmentLeft + SegmentWidths[i];
        m_RegionSegments[i].bottom = Top + Height;
        SegmentLeft = m_RegionSegments[i].right;
    }

    m_CoverRect.left = m_RegionRect.left - GroupGap - CoverWidth;
    m_CoverRect.top = Top;
    m_CoverRect.right = m_CoverRect.left + CoverWidth;
    m_CoverRect.bottom = Top + Height;
    int CoverLeft = m_CoverRect.left;
    for (int i = 0; i < CoverStyle_Count; i++)
    {
        m_CoverSegments[i].left = CoverLeft;
        m_CoverSegments[i].top = Top;
        m_CoverSegments[i].right = i == CoverStyle_Count - 1 ? m_CoverRect.right : CoverLeft + CoverWidths[i];
        m_CoverSegments[i].bottom = Top + Height;
        CoverLeft = m_CoverSegments[i].right;
    }

    m_ViewTableRect.left = m_CoverRect.left - GroupGap - ButtonWidth;
    m_ViewTableRect.top = Top;
    m_ViewTableRect.right = m_ViewTableRect.left + ButtonWidth;
    m_ViewTableRect.bottom = Top + Height;

    m_ViewLargeRect.left = m_ViewTableRect.left - ButtonWidth;
    m_ViewLargeRect.top = Top;
    m_ViewLargeRect.right = m_ViewLargeRect.left + ButtonWidth;
    m_ViewLargeRect.bottom = Top + Height;

    m_ViewCompactRect.left = m_ViewLargeRect.left - ButtonWidth;
    m_ViewCompactRect.top = Top;
    m_ViewCompactRect.right = m_ViewCompactRect.left + ButtonWidth;
    m_ViewCompactRect.bottom = Top + Height;

    // Library / Recent / Favorites tabs sit in the empty strip below the search controls.
    // Same outer margin as the controls above, but adjacent like the other groups.
    int TabLeft = Margin;
    int TabRight = Right;
    int TabBottom = TopBarHeight() - Scaled(12, Scale);
    int TabTop = TabBottom - Height;
    int TabWidth = ShellMax((int)Section_Count, (TabRight - TabLeft) / Section_Count);
    for (int i = 0; i < Section_Count; i++)
    {
        m_SectionRects[i].left = TabLeft + i * TabWidth;
        m_SectionRects[i].top = TabTop;
        m_SectionRects[i].right = i == Section_Count - 1 ? TabRight : m_SectionRects[i].left + TabWidth;
        m_SectionRects[i].bottom = TabBottom;
    }

    int ClearSize = Scaled(16, Scale);
    int ClearGap = Scaled(5, Scale);
    m_SearchClearRect.left = Right - ClearGap - ClearSize;
    m_SearchClearRect.top = Top + (Height - ClearSize) / 2;
    m_SearchClearRect.right = m_SearchClearRect.left + ClearSize;
    m_SearchClearRect.bottom = m_SearchClearRect.top + ClearSize;
}

void CPJ64Plus::OnSize(int Width, int Height)
{
    m_ClientWidth = Width;
    m_ClientHeight = Height;
    RECT Client = {0, 0, Width, Height};
    UpdateTopBarRects(Client);
    UpdateHeaderRects(Client);
    BuildView();
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CPJ64Plus::ScrollTo(int Offset)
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

// Remove release tags such as "(U)", "(M5)" and "[!]" from a name for display
// only. Region detection and cover matching keep using the original ROM fields.
std::string StripNameTags(const std::string & Value)
{
    std::string Without;
    size_t i = 0;
    while (i < Value.length())
    {
        if (Value[i] == '(')
        {
            size_t Close = Value.find(')', i + 1);
            if (Close != std::string::npos)
            {
                i = Close + 1;
                continue;
            }
        }
        if (Value[i] == '[')
        {
            size_t Close = Value.find(']', i + 1);
            if (Close != std::string::npos)
            {
                i = Close + 1;
                continue;
            }
        }
        Without.push_back(Value[i]);
        i++;
    }

    std::string Clean;
    bool PendingSpace = false;
    for (size_t n = 0; n < Without.length(); n++)
    {
        unsigned char c = (unsigned char)Without[n];
        if (c == ' ' || c == '\t')
        {
            if (!Clean.empty())
            {
                PendingSpace = true;
            }
            continue;
        }
        if (PendingSpace)
        {
            Clean.push_back(' ');
            PendingSpace = false;
        }
        Clean.push_back((char)c);
    }
    return Clean;
}

std::wstring CPJ64Plus::DisplayTitle(const CRomList::ROM_INFO * Info) const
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

    std::string Clean = StripNameTags(Title == nullptr ? std::string() : std::string(Title));
    if (Clean.empty())
    {
        Clean = StripNameTags(Info->FileName);
    }
    if (Clean.empty() && Title != nullptr)
    {
        Clean = Title;
    }
    return ToWide(Clean.c_str());
}

std::wstring CPJ64Plus::MetaLine(const CRomList::ROM_INFO * Info) const
{
    if (Info == nullptr)
    {
        return std::wstring();
    }

    std::string Meta;
    std::string Genre = GenreCategory(Info->Genre);
    if (!Genre.empty())
    {
        Meta = Genre;
    }
    if (Info->Players > 0)
    {
        if (!Meta.empty())
        {
            Meta += "  -  ";
        }
        Meta += stdstr_f("%dP", Info->Players);
    }
    // Version takes the spot the game ID used to occupy in the tile metadata.
    std::string Version = RomVersionText(Info);
    if (!Version.empty() && Version != "\xE2\x80\x94")
    {
        if (!Meta.empty())
        {
            Meta += "  -  ";
        }
        Meta += Version;
    }
    return ToWide(Meta.empty() ? "Nintendo 64" : Meta.c_str());
}

bool CPJ64Plus::MatchesSearch(const CRomList::ROM_INFO * Info) const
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

    std::string Version = RomVersionText(Info);
    int RegionId = RomRegion(Info);
    std::string Region = RegionCodeText(RegionId);
    std::string RegionName = RegionNameText(RegionId);
    std::string Genre = GenreCategory(Info->Genre);
    const char * Fields[] = {
        Title, Info->Name, Info->FileName, Info->szFullFileName,
        Info->InternalName, Info->CartID, Info->Status, Info->Genre, Genre.c_str(), Info->Developer,
        Version.c_str(), Region.c_str(), RegionName.c_str()};
    for (size_t i = 0; i < sizeof(Fields) / sizeof(Fields[0]); i++)
    {
        if (ContainsAscii(Fields[i] == nullptr ? "" : Fields[i], Query))
        {
            return true;
        }
    }
    return false;
}

int CPJ64Plus::RomRegion(const CRomList::ROM_INFO * Info) const
{
    return DetectRomRegion(Info);
}

bool CPJ64Plus::MatchesRegion(const CRomList::ROM_INFO * Info) const
{
    if (m_RegionFilter == ShellRegion_All)
    {
        return true;
    }
    return RomRegion(Info) == m_RegionFilter;
}

bool CPJ64Plus::MatchesFilters(const CRomList::ROM_INFO * Info) const
{
    return MatchesSearch(Info) && MatchesRegion(Info);
}

void CPJ64Plus::BuildVisibleRoms(void)
{
    int PreviousRom = m_SelectedRom;

    std::vector<std::string> RecentFiles;
    if (m_Section == Section_Recent)
    {
        RecentFiles = RecentRomFiles();
    }

    m_VisibleRoms.clear();
    size_t RomCount = m_RomBrowser.RomInfoCount();
    std::vector<int> RecentRank(RomCount, -1);
    for (size_t i = 0; i < RomCount; i++)
    {
        const CRomList::ROM_INFO * Info = m_RomBrowser.RomInfo(i);
        if (Info == nullptr || !MatchesFilters(Info))
        {
            continue;
        }

        if (m_Section == Section_Recent)
        {
            int Rank = -1;
            for (size_t r = 0; r < RecentFiles.size(); r++)
            {
                if (_stricmp(RecentFiles[r].c_str(), Info->szFullFileName) == 0)
                {
                    Rank = (int)r;
                    break;
                }
            }
            if (Rank < 0)
            {
                continue;
            }
            RecentRank[i] = Rank;
        }
        else if (m_Section == Section_Favorites && !IsFavorite(Info))
        {
            continue;
        }
        m_VisibleRoms.push_back((int)i);
    }

    // Filter first, then sort: both views consume m_VisibleRoms in this order.
    std::stable_sort(m_VisibleRoms.begin(), m_VisibleRoms.end(), [this, &RecentRank](int Left, int Right) {
        const CRomList::ROM_INFO * LeftInfo = m_RomBrowser.RomInfo(Left);
        const CRomList::ROM_INFO * RightInfo = m_RomBrowser.RomInfo(Right);
        if (m_Section == Section_Recent)
        {
            // Recent is ordered by last played, newest first; the table's
            // column sort must not reorder it by name.
            int LeftRank = Left >= 0 && Left < (int)RecentRank.size() ? RecentRank[Left] : -1;
            int RightRank = Right >= 0 && Right < (int)RecentRank.size() ? RecentRank[Right] : -1;
            if (LeftRank != RightRank)
            {
                return LeftRank < RightRank;
            }
            return SortTitle(LeftInfo) < SortTitle(RightInfo);
        }
        if (m_SortColumn == Column_Favorite)
        {
            bool LeftFavorite = IsFavorite(LeftInfo);
            bool RightFavorite = IsFavorite(RightInfo);
            if (LeftFavorite != RightFavorite)
            {
                return m_SortAscending ? LeftFavorite : RightFavorite;
            }
            return SortTitle(LeftInfo) < SortTitle(RightInfo);
        }

        std::string A = SortKeyForColumn(LeftInfo, m_SortColumn);
        std::string B = SortKeyForColumn(RightInfo, m_SortColumn);
        if (A != B)
        {
            return m_SortAscending ? A < B : A > B;
        }
        // Deterministic tie-break keeps equal keys stable across refreshes.
        return SortTitle(LeftInfo) < SortTitle(RightInfo);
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

void CPJ64Plus::BuildView(void)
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

void CPJ64Plus::BuildRows(void)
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

    int Left = Margin;
    int Right = ShellMax(Left + 1, m_ClientWidth - Margin - Gutter);
    int ColumnWidths[Column_Count];
    ComputeColumnWidths(Right - Left, ColumnWidths);
    int StatusLeft = Left;
    for (int c = 0; c < Column_Status; c++)
    {
        StatusLeft += ColumnWidths[c];
    }
    int StatusIconSize = Scaled(16, Scale);
    int PlayTimeLeft = Left;
    for (int c = 0; c < Column_PlayTime; c++)
    {
        PlayTimeLeft += ColumnWidths[c];
    }
    int FileLeft = Left;
    for (int c = 0; c < Column_File; c++)
    {
        FileLeft += ColumnWidths[c];
    }
    int FileIconSize = Scaled(16, Scale);
    int FavoriteLeft = Left;
    for (int c = 0; c < Column_Favorite; c++)
    {
        FavoriteLeft += ColumnWidths[c];
    }
    int FavoriteSize = Scaled(24, Scale);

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
        Row.StatusIconRect.left = StatusLeft + Scaled(2, Scale);
        Row.StatusIconRect.right = Row.StatusIconRect.left + StatusIconSize;
        Row.StatusIconRect.top = Row.Rect.top + (RowHeight - StatusIconSize) / 2;
        Row.StatusIconRect.bottom = Row.StatusIconRect.top + StatusIconSize;
        Row.PlayTimeRect.left = PlayTimeLeft;
        Row.PlayTimeRect.right = PlayTimeLeft + ColumnWidths[Column_PlayTime];
        Row.PlayTimeRect.top = Row.Rect.top;
        Row.PlayTimeRect.bottom = Row.Rect.bottom;
        Row.FileIconRect.left = FileLeft + ShellMax(0, (ColumnWidths[Column_File] - FileIconSize) / 2);
        Row.FileIconRect.right = Row.FileIconRect.left + FileIconSize;
        Row.FileIconRect.top = Row.Rect.top + (RowHeight - FileIconSize) / 2;
        Row.FileIconRect.bottom = Row.FileIconRect.top + FileIconSize;
        Row.FavoriteIconRect.left = FavoriteLeft + ShellMax(0, (ColumnWidths[Column_Favorite] - FavoriteSize) / 2);
        Row.FavoriteIconRect.right = Row.FavoriteIconRect.left + FavoriteSize;
        Row.FavoriteIconRect.top = Row.Rect.top + (RowHeight - FavoriteSize) / 2;
        Row.FavoriteIconRect.bottom = Row.FavoriteIconRect.top + FavoriteSize;
        Row.RomIndex = m_VisibleRoms[i];
        Row.Title = DisplayTitle(Info);
        Row.CartID = Info->CartID[0] != 0 ? ToWide(Info->CartID) : ToWide("\xE2\x80\x94");
        int Region = RomRegion(Info);
        Row.Region = ToWide(RegionNameText(Region).c_str());
        Row.RegionCode = ToWide(RegionCodeText(Region).c_str());
        Row.Version = ToWide(RomVersionText(Info).c_str());
        Row.Status = Info->Status[0] != 0 && strcmp(Info->Status, "Unknown") != 0
                         ? ToWide(Info->Status)
                         : ToWide("\xE2\x80\x94");
        std::string Genre = GenreCategory(Info->Genre);
        Row.Genre = !Genre.empty() ? ToWide(Genre.c_str()) : std::wstring(L"-");
        Row.Players = Info->Players > 0 ? stdstr_f("%d", Info->Players).ToUTF16() : ToWide("\xE2\x80\x94");
        Row.FileName = Info->FileName[0] != 0 ? ToWide(Info->FileName) : ToWide("\xE2\x80\x94");
        std::string PlayTime = CPlayTime::Format(PlayTimeSeconds(Info));
        Row.PlayTime = PlayTime.empty() ? ToWide("\xE2\x80\x94") : ToWide(PlayTime.c_str());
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

void CPJ64Plus::BuildTiles(void)
{
    m_Tiles.clear();

    float Scale = ShellScale();
    int Top = TopBarHeight();
    int Margin = Scaled(24, Scale);
    int Gap = Scaled(18, Scale);
    int Columns = ShellMax(1, TileColumns());
    int Rows = (int)((m_VisibleRoms.size() + (size_t)(Columns - 1)) / (size_t)Columns);

    int TileHeight = Scaled(m_GridZoom == GridZoom_Large ? 420 : 250, Scale);
    if (m_GridZoom == GridZoom_Large && Rows >= 2)
    {
        // Shrink just enough so exactly two rows fit the viewport, so the
        // bottom row is never clipped on a maximized 1080p window.
        int AvailableHeight = m_ClientHeight - Top - Margin * 2;
        int Fitted = (AvailableHeight - Gap) / 2;
        if (Fitted > 0)
        {
            TileHeight = ShellMax(Scaled(260, Scale), ShellMin(TileHeight, Fitted));
        }
    }

    // Spread the tiles across the available width instead of leaving a large
    // empty strip on the right when the shell is maximized.
    int Available = m_ClientWidth - Margin * 2;
    int TileWidth = ShellMax(Scaled(120, Scale), (Available - (Columns - 1) * Gap) / Columns);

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
        Tile.Rect.left = Margin + Column * (TileWidth + Gap);
        Tile.Rect.top = Top + Margin + Row * (TileHeight + Gap) - m_ScrollY;
        Tile.Rect.right = Tile.Rect.left + TileWidth;
        Tile.Rect.bottom = Tile.Rect.top + TileHeight;
        Tile.RomIndex = m_VisibleRoms[Index];
        Tile.Title = DisplayTitle(Info);
        Tile.Subtitle = MetaLine(Info);

        int TitleArea = Scaled(m_GridZoom == GridZoom_Large ? 100 : 92, Scale);
        int CoverHeight = ShellMax(Scaled(80, Scale), (int)(Tile.Rect.bottom - Tile.Rect.top) - TitleArea);
        int TitleTop = Tile.Rect.top + Scaled(8, Scale) + CoverHeight + Scaled(10, Scale);
        int SubTop = TitleTop + Scaled(42, Scale) + Scaled(2, Scale);
        int SubBottom = Tile.Rect.bottom - Scaled(8, Scale);
        int StatusIconSize = Scaled(16, Scale);
        Tile.FileIconRect.right = Tile.Rect.right - Scaled(12, Scale);
        Tile.FileIconRect.left = Tile.FileIconRect.right - StatusIconSize;
        Tile.FileIconRect.top = SubTop + (SubBottom - SubTop - StatusIconSize) / 2;
        Tile.FileIconRect.bottom = Tile.FileIconRect.top + StatusIconSize;
        Tile.StatusIconRect.right = Tile.FileIconRect.left - Scaled(6, Scale);
        Tile.StatusIconRect.left = Tile.StatusIconRect.right - StatusIconSize;
        Tile.StatusIconRect.top = Tile.FileIconRect.top;
        Tile.StatusIconRect.bottom = Tile.FileIconRect.bottom;
        Tile.PlayTimeIconRect.right = Tile.StatusIconRect.left - Scaled(6, Scale);
        Tile.PlayTimeIconRect.left = Tile.PlayTimeIconRect.right - StatusIconSize;
        Tile.PlayTimeIconRect.top = Tile.StatusIconRect.top;
        Tile.PlayTimeIconRect.bottom = Tile.StatusIconRect.bottom;
        int FavoriteSize = Scaled(24, Scale);
        int TitleLineHeight = m_TitleLineHeight > 0 ? m_TitleLineHeight : Scaled(18, Scale);
        Tile.FavoriteIconRect.right = Tile.Rect.right - Scaled(10, Scale);
        Tile.FavoriteIconRect.left = Tile.FavoriteIconRect.right - FavoriteSize;
        Tile.FavoriteIconRect.top = TitleTop + (TitleLineHeight - FavoriteSize) / 2;
        Tile.FavoriteIconRect.bottom = Tile.FavoriteIconRect.top + FavoriteSize;
        m_Tiles.push_back(Tile);
    }

    if (m_Cursor >= (int)m_Tiles.size())
    {
        m_Cursor = m_Tiles.empty() ? 0 : (int)m_Tiles.size() - 1;
    }
}

void CPJ64Plus::DrawBackground(HDC hdc, const RECT & rc)
{
    FillRect(hdc, &rc, m_BackgroundBrush);

    RECT Top;
    Top.left = 0;
    Top.top = 0;
    Top.right = rc.right;
    Top.bottom = TopBarHeight();
    FillRect(hdc, &Top, m_WellBrush);

    HPEN Pen = CreatePen(PS_SOLID, 1, ShellColor_Border());
    HGDIOBJ OldPen = SelectObject(hdc, Pen);
    MoveToEx(hdc, 0, Top.bottom - 1, nullptr);
    LineTo(hdc, rc.right, Top.bottom - 1);
    SelectObject(hdc, OldPen);
    DeleteObject(Pen);
}

void CPJ64Plus::DrawSearchBox(HDC hdc, const RECT & rc)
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
            FillRect(hdc, &m_SearchClearRect, m_SelectionBrush);
        }

        const UINT ClearIcon = Hovered ? IDI_ClearAccent : IDI_ClearMuted;
        CIcon Clear = LoadShellIcon(ClearIcon, IconSize);
        DrawShellIcon(hdc, m_SearchClearRect.left + (m_SearchClearRect.right - m_SearchClearRect.left - IconSize) / 2,
                      m_SearchClearRect.top + (m_SearchClearRect.bottom - m_SearchClearRect.top - IconSize) / 2, Clear, IconSize);
    }
}

void CPJ64Plus::DrawGridGlyph(HDC hdc, const RECT & Button, bool Large, bool Highlight)
{
    float Scale = ShellScale();
    int Count = Large ? 2 : 3;
    int Size = Scaled(Large ? 6 : 3, Scale);
    int Gap = Scaled(2, Scale);
    int Block = Count * Size + (Count - 1) * Gap;
    int Left = Button.left + (Button.right - Button.left - Block) / 2;
    int Top = Button.top + (Button.bottom - Button.top - Block) / 2;
    HBRUSH Brush = Highlight ? m_AccentBrush : m_MutedTextBrush;
    for (int Row = 0; Row < Count; Row++)
    {
        for (int Col = 0; Col < Count; Col++)
        {
            RECT Cell;
            Cell.left = Left + Col * (Size + Gap);
            Cell.top = Top + Row * (Size + Gap);
            Cell.right = Cell.left + Size;
            Cell.bottom = Cell.top + Size;
            FillRect(hdc, &Cell, Brush);
        }
    }
}

void CPJ64Plus::DrawViewButtons(HDC hdc)
{
    float Scale = ShellScale();
    const int IconSize = Scaled(14, Scale);

    struct VIEW_BUTTON
    {
        const RECT * Rect;
        int Hit;
        bool Active;
        bool Grid;
        bool Large;
    };

    const VIEW_BUTTON Buttons[3] =
        {
            {&m_ViewCompactRect, Hit_ViewGridCompact, m_ViewMode == ShellView_Grid && m_GridZoom == GridZoom_Compact, true, false},
            {&m_ViewLargeRect, Hit_ViewGridLarge, m_ViewMode == ShellView_Grid && m_GridZoom == GridZoom_Large, true, true},
            {&m_ViewTableRect, Hit_ViewTable, m_ViewMode == ShellView_Table, false, false}};

    for (int i = 0; i < 3; i++)
    {
        const RECT & Button = *Buttons[i].Rect;
        bool Highlight = Buttons[i].Active || m_HoverHit == Buttons[i].Hit;
        FillRect(hdc, &Button, Highlight ? m_SelectionBrush : m_WellBrush);
        FrameRect(hdc, &Button, Highlight ? m_AccentBrush : m_BorderBrush);

        if (Buttons[i].Grid)
        {
            DrawGridGlyph(hdc, Button, Buttons[i].Large, Highlight);
        }
        else
        {
            int IconX = Button.left + (Button.right - Button.left - IconSize) / 2;
            int IconY = Button.top + (Button.bottom - Button.top - IconSize) / 2;
            CIcon Icon = LoadShellIcon(Highlight ? IDI_ListAccent : IDI_ListMuted, IconSize);
            DrawShellIcon(hdc, IconX, IconY, Icon, IconSize);
        }
    }
}

void CPJ64Plus::DrawRegionFilter(HDC hdc)
{
    const UINT Icons[ShellRegion_Count] = {IDI_RegionAll, IDI_RegionEU, IDI_RegionUSA, IDI_RegionJapan};

    float Scale = ShellScale();
    const int IconSize = Scaled(18, Scale);
    for (int i = 0; i < ShellRegion_Count; i++)
    {
        int Region = ShellRegionOrder[i];
        RECT Segment = m_RegionSegments[i];
        bool Active = m_RegionFilter == Region;
        bool Hovered = m_HoverHit == Hit_Region && m_HoverRegion == Region;
        FillRect(hdc, &Segment, Active || Hovered ? m_SelectionBrush : m_WellBrush);
        FrameRect(hdc, &Segment, Active || Hovered ? m_AccentBrush : m_BorderBrush);

        HICON Icon = LoadShellIcon(Icons[Region], IconSize);
        if (Icon != nullptr)
        {
            // Icon-only segment; the label lives in the hover hint.
            int IconLeft = Segment.left + (Segment.right - Segment.left - IconSize) / 2;
            int IconTop = Segment.top + (Segment.bottom - Segment.top - IconSize) / 2;
            DrawShellIcon(hdc, IconLeft, IconTop, Icon, IconSize);
            DestroyIcon(Icon);
        }
    }
}

void CPJ64Plus::DrawCoverStyleFilter(HDC hdc)
{
    const UINT Icons[CoverStyle_Count][2] = {
        {IDI_CoverTitleMuted, IDI_CoverTitleAccent},
        {IDI_CoverBoxMuted, IDI_CoverBoxAccent}};

    float Scale = ShellScale();
    int IconSize = Scaled(18, Scale);
    for (int i = 0; i < CoverStyle_Count; i++)
    {
        RECT Segment = m_CoverSegments[i];
        bool Active = m_CoverStyle == i;
        bool Hovered = m_HoverHit == Hit_CoverStyle && m_HoverCoverStyle == i;
        FillRect(hdc, &Segment, Active || Hovered ? m_SelectionBrush : m_WellBrush);
        FrameRect(hdc, &Segment, Active || Hovered ? m_AccentBrush : m_BorderBrush);

        HICON Icon = LoadShellIcon(Icons[i][Active || Hovered ? 1 : 0], IconSize);
        if (Icon != nullptr)
        {
            int IconLeft = Segment.left + (Segment.right - Segment.left - IconSize) / 2;
            int IconTop = Segment.top + (Segment.bottom - Segment.top - IconSize) / 2;
            DrawShellIcon(hdc, IconLeft, IconTop, Icon, IconSize);
            DestroyIcon(Icon);
        }
    }
}

void CPJ64Plus::DrawTopBar(HDC hdc, const RECT & rc)
{
    UpdateTopBarRects(rc);

    float Scale = ShellScale();

    SetBkMode(hdc, TRANSPARENT);
    HGDIOBJ OldFont = SelectObject(hdc, m_SmallFont);
    SetTextColor(hdc, ShellColor_Muted());
    std::wstring Count = stdstr_f("%d games", (int)m_VisibleRoms.size()).ToUTF16();
    RECT CountRect;
    CountRect.left = m_SearchRect.left;
    CountRect.top = m_SearchRect.bottom + Scaled(4, Scale);
    CountRect.right = m_SearchRect.right;
    CountRect.bottom = CountRect.top + Scaled(22, Scale);
    DrawTextW(hdc, Count.c_str(), (int)Count.length(), &CountRect, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);
    SelectObject(hdc, OldFont);

    // Center the logo in the strip between the top of the shell and the top of
    // the Library/Recent/Favorites tabs.
    int LogoHeight = Scaled(ShellLogoHeight, Scale);
    int LogoTop = (m_SectionRects[0].top - LogoHeight) / 2;
    RECT Logo = {Scaled(ShellLogoLeft, Scale), LogoTop,
                 Scaled(ShellLogoLeft + ShellLogoWidth, Scale), LogoTop + LogoHeight};
    DrawShellLogo(hdc, Logo);

    DrawSectionTabs(hdc);
    DrawSearchBox(hdc, m_SearchRect);
    DrawViewButtons(hdc);
    DrawRegionFilter(hdc);
    DrawCoverStyleFilter(hdc);
}

void CPJ64Plus::DrawSectionTabs(HDC hdc)
{
    const wchar_t * Labels[Section_Count] = {L"Library", L"Recent", L"Favorites"};
    const UINT Icons[Section_Count][2] = {
        {IDI_LibraryMuted, IDI_LibraryAccent},
        {IDI_HistoryMuted, IDI_HistoryAccent},
        {IDI_StarMuted, IDI_StarAccent}};

    float Scale = ShellScale();
    const int IconSize = Scaled(14, Scale);
    HGDIOBJ OldFont = SelectObject(hdc, m_SmallFont);
    SetBkMode(hdc, TRANSPARENT);

    for (int i = 0; i < Section_Count; i++)
    {
        RECT Tab = m_SectionRects[i];
        bool Active = i == m_Section;
        bool Hovered = m_HoverHit == Hit_Section && m_HoverSection == i;
        FillRect(hdc, &Tab, Active || Hovered ? m_SelectionBrush : m_WellBrush);
        FrameRect(hdc, &Tab, Active || Hovered ? m_AccentBrush : m_BorderBrush);

        int IconX = Tab.left + Scaled(8, Scale);
        int IconY = Tab.top + (Tab.bottom - Tab.top - IconSize) / 2;
        CIcon Icon = LoadShellIcon(Icons[i][Active || Hovered ? 1 : 0], IconSize);
        DrawShellIcon(hdc, IconX, IconY, Icon, IconSize);

        RECT Text = Tab;
        Text.left += Scaled(26, Scale);
        SetTextColor(hdc, Active || Hovered ? ShellColor_Accent() : ShellColor_Muted());
        DrawTextW(hdc, Labels[i], (int)wcslen(Labels[i]), &Text,
                  DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    }
    SelectObject(hdc, OldFont);
}

void CPJ64Plus::DrawContent(HDC hdc, const RECT & rc)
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

void CPJ64Plus::DrawTable(HDC hdc, const RECT & rc)
{
    float Scale = ShellScale();
    RECT Content = ContentRect(rc);
    UpdateHeaderRects(rc);
    int ColumnWidths[Column_Count];
    ComputeColumnWidths(Content.right - Content.left, ColumnWidths);

    const wchar_t * Headers[Column_Count] = {
        L"Game", L"Version", L"Region", L"Play Time", L"Genre", L"Players", L"Status", L"ID", L"File", L"Fav"};
    RECT Header = Content;
    Header.top = TopBarHeight();
    Header.bottom = Header.top + TableHeaderHeight();
    FillRect(hdc, &Header, m_WellBrush);

    HGDIOBJ OldFont = SelectObject(hdc, m_SmallFont);
    SetBkMode(hdc, TRANSPARENT);
    for (int i = 0; i < Column_Count; i++)
    {
        RECT Cell = m_HeaderRects[i];
        SetTextColor(hdc, ShellColor_Accent());
        RECT Text = Cell;
        int ArrowX = Cell.right - Scaled(9, Scale);
        if (i == m_SortColumn)
        {
            int LabelLength = (int)wcslen(Headers[i]);
            SIZE LabelSize;
            memset(&LabelSize, 0, sizeof(LabelSize));
            GetTextExtentPoint32W(hdc, Headers[i], LabelLength, &LabelSize);
            ArrowX = ShellMin(Text.left + (int)LabelSize.cx + Scaled(12, Scale), Cell.right - Scaled(9, Scale));
            Text.right = (LONG)ShellMax((int)Text.left, ShellMin((int)Text.right, ArrowX - Scaled(6, Scale)));
        }
        DrawTextW(hdc, Headers[i], (int)wcslen(Headers[i]), &Text,
                  (i == Column_File ? DT_CENTER : DT_LEFT) | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);

        if (i == m_SortColumn)
        {
            int CenterX = ArrowX;
            int CenterY = (Cell.top + Cell.bottom) / 2;
            int Size = Scaled(4, Scale);
            POINT Arrow[3];
            if (m_SortAscending)
            {
                Arrow[0] = {CenterX, CenterY - Size};
                Arrow[1] = {CenterX - Size, CenterY + Size};
                Arrow[2] = {CenterX + Size, CenterY + Size};
            }
            else
            {
                Arrow[0] = {CenterX, CenterY + Size};
                Arrow[1] = {CenterX - Size, CenterY - Size};
                Arrow[2] = {CenterX + Size, CenterY - Size};
            }
            HGDIOBJ OldBrush = SelectObject(hdc, m_AccentBrush);
            Polygon(hdc, Arrow, 3);
            SelectObject(hdc, OldBrush);
        }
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
    int FlagSize = Scaled(16, Scale);
    for (size_t i = 0; i < m_Rows.size(); i++)
    {
        const SHELL_ROW & Row = m_Rows[i];
        if (Row.Rect.bottom < Content.top || Row.Rect.top > Content.bottom)
        {
            continue;
        }

        bool Focused = (int)i == m_Cursor;
        bool Hovered = (int)i == m_HoverTile;
        FillRect(hdc, &Row.Rect, Focused || Hovered ? m_SelectionBrush : m_SurfaceBrush);
        if (Focused)
        {
            FrameRect(hdc, &Row.Rect, m_AccentBrush);
        }

        RECT Logo = Row.Rect;
        Logo.right = Row.Rect.left + ColumnWidths[Column_Game];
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

        const std::wstring Values[Column_Count] = {
            Row.Title, Row.Version, Row.RegionCode, Row.PlayTime, Row.Genre, Row.Players, Row.Status, Row.CartID, Row.FileName, L""};
        RECT RowCell = Row.Rect;
        for (int c = 0; c < Column_Count; c++)
        {
            RowCell.right = RowCell.left + ColumnWidths[c];
            RECT TextCell = RowCell;
            if (c == Column_Game)
            {
                TextCell.left = Logo.right + Scaled(8, Scale);
            }
            if (c == Column_Region)
            {
                DrawRegionIcon(hdc, RowCell.left + Pad, RowCell.top + (Row.Rect.bottom - Row.Rect.top - FlagSize) / 2,
                               FlagSize, RomRegion(Info));
            }
            if (c == Column_Status)
            {
                UINT StatusIcon = Info == nullptr ? 0 : CompatibilityIcon(Info->Status);
                int IconSize = Row.StatusIconRect.right - Row.StatusIconRect.left;
                if (StatusIcon != 0 && IconSize > 0)
                {
                    HICON Icon = LoadShellIcon(StatusIcon, IconSize);
                    if (Icon != nullptr)
                    {
                        DrawShellIcon(hdc, Row.StatusIconRect.left, Row.StatusIconRect.top, Icon, IconSize);
                        DestroyIcon(Icon);
                    }
                }
            }
            if (c == Column_File)
            {
                int IconSize = Row.FileIconRect.right - Row.FileIconRect.left;
                HICON FileIcon = LoadShellIcon(IDI_FileMuted, IconSize);
                if (FileIcon != nullptr)
                {
                    DrawShellIcon(hdc, Row.FileIconRect.left, Row.FileIconRect.top, FileIcon, IconSize);
                    DestroyIcon(FileIcon);
                }
            }
            if (c == Column_Favorite)
            {
                bool FavHovered = m_HoverHit == Hit_Favorite && m_HoverTile == (int)i;
                FillRect(hdc, &Row.FavoriteIconRect, m_WellBrush);
                FrameRect(hdc, &Row.FavoriteIconRect, FavHovered ? m_AccentBrush : m_BorderBrush);
                UINT FavoriteIcon = Info != nullptr && IsFavorite(Info) ? IDI_StarAccent : IDI_StarMuted;
                int FavoriteSize = Scaled(16, Scale);
                HICON Favorite = LoadShellIcon(FavoriteIcon, FavoriteSize);
                if (Favorite != nullptr)
                {
                    int FavoriteX = Row.FavoriteIconRect.left + (Row.FavoriteIconRect.right - Row.FavoriteIconRect.left - FavoriteSize) / 2;
                    int FavoriteY = Row.FavoriteIconRect.top + (Row.FavoriteIconRect.bottom - Row.FavoriteIconRect.top - FavoriteSize) / 2;
                    DrawShellIcon(hdc, FavoriteX, FavoriteY, Favorite, FavoriteSize);
                    DestroyIcon(Favorite);
                }
            }
            COLORREF TextColor = c == Column_Game ? ShellColor_Text() : ShellColor_Muted();
            if (Focused && c == Column_Game)
            {
                TextColor = ShellColor_Accent();
            }
            SetTextColor(hdc, TextColor);
            if (c != Column_Region && c != Column_Status && c != Column_File && c != Column_Favorite)
            {
                DrawTextW(hdc, Values[c].c_str(), (int)Values[c].length(), &TextCell,
                          DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
            }
            RowCell.left = RowCell.right;
        }
    }
    SelectObject(hdc, OldFont);

    RestoreDC(hdc, -1);
    DrawScrollBar(hdc, rc);
}

void CPJ64Plus::DrawTiles(HDC hdc, const RECT & rc)
{
    float Scale = ShellScale();
    int ClipTop = TopBarHeight();
    int ClipLeft = 0;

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
            FillRect(hdc, &Tile.Rect, m_SelectionBrush);
        }

        RECT Border = Tile.Rect;
        FrameRect(hdc, &Border, Focused ? m_AccentBrush : m_BorderBrush);
        if (Focused)
        {
            InflateRect(&Border, -1, -1);
            FrameRect(hdc, &Border, m_AccentBrush);
        }

        int TitleArea = Scaled(m_GridZoom == GridZoom_Large ? 100 : 92, Scale);
        int CoverHeight = ShellMax(Scaled(80, Scale), (int)(Tile.Rect.bottom - Tile.Rect.top) - TitleArea);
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
        TitleRect.right = Tile.FavoriteIconRect.left - Scaled(8, Scale);
        TitleRect.top = Cover.bottom + Scaled(10, Scale);
        TitleRect.bottom = TitleRect.top + Scaled(42, Scale);

        HGDIOBJ OldFont = SelectObject(hdc, m_UiFont);
        SetTextColor(hdc, ShellColor_Text());
        DrawTextW(hdc, Tile.Title.c_str(), (int)Tile.Title.length(), &TitleRect,
                  DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);

        bool FavHovered = m_HoverHit == Hit_Favorite && m_HoverTile == (int)i;
        FillRect(hdc, &Tile.FavoriteIconRect, m_WellBrush);
        FrameRect(hdc, &Tile.FavoriteIconRect, FavHovered ? m_AccentBrush : m_BorderBrush);
        UINT FavoriteIcon = Info != nullptr && IsFavorite(Info) ? IDI_StarAccent : IDI_StarMuted;
        int FavoriteSize = Scaled(16, Scale);
        HICON Favorite = LoadShellIcon(FavoriteIcon, FavoriteSize);
        if (Favorite != nullptr)
        {
            int FavoriteX = Tile.FavoriteIconRect.left + (Tile.FavoriteIconRect.right - Tile.FavoriteIconRect.left - FavoriteSize) / 2;
            int FavoriteY = Tile.FavoriteIconRect.top + (Tile.FavoriteIconRect.bottom - Tile.FavoriteIconRect.top - FavoriteSize) / 2;
            DrawShellIcon(hdc, FavoriteX, FavoriteY, Favorite, FavoriteSize);
            DestroyIcon(Favorite);
        }

        RECT SubRect = Tile.Rect;
        SubRect.left += Scaled(12, Scale);
        SubRect.right -= Scaled(12, Scale);
        SubRect.top = TitleRect.bottom + Scaled(2, Scale);
        SubRect.bottom = Tile.Rect.bottom - Scaled(8, Scale);
        SelectObject(hdc, m_SmallFont);
        std::wstring Subtitle = Tile.Subtitle;
        int RegionId = RomRegion(Info);
        if (RegionIconResource(RegionId) != 0)
        {
            int FlagSize = Scaled(16, Scale);
            int FlagTop = SubRect.top + (SubRect.bottom - SubRect.top - FlagSize) / 2;
            DrawRegionIcon(hdc, SubRect.left, FlagTop, FlagSize, RegionId);
            SubRect.left += FlagSize;
            Subtitle = L"  -  " + Subtitle;
        }
        int IconSize = Tile.StatusIconRect.right - Tile.StatusIconRect.left;
        RECT MetaRect = SubRect;
        if (IconSize > 0)
        {
            MetaRect.right = ShellMax(MetaRect.left, Tile.PlayTimeIconRect.left - Scaled(6, Scale));
        }
        DrawMetaLine(hdc, MetaRect, Subtitle);

        DrawPlayTimeIcon(hdc, Tile.PlayTimeIconRect, IconSize);

        UINT StatusIcon = Info == nullptr ? 0 : CompatibilityIcon(Info->Status);
        if (StatusIcon != 0 && IconSize > 0)
        {
            HICON Icon = LoadShellIcon(StatusIcon, IconSize);
            if (Icon != nullptr)
            {
                DrawShellIcon(hdc, Tile.StatusIconRect.left, Tile.StatusIconRect.top, Icon, IconSize);
                DestroyIcon(Icon);
            }
        }

        int FileIconSize = Tile.FileIconRect.right - Tile.FileIconRect.left;
        HICON FileIcon = LoadShellIcon(IDI_FileMuted, FileIconSize);
        if (FileIcon != nullptr)
        {
            DrawShellIcon(hdc, Tile.FileIconRect.left, Tile.FileIconRect.top, FileIcon, FileIconSize);
            DestroyIcon(FileIcon);
        }
        SelectObject(hdc, OldFont);
    }

    RestoreDC(hdc, -1);
    DrawScrollBar(hdc, rc);
}

RECT CPJ64Plus::ScrollBarTrack(const RECT & Client) const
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

RECT CPJ64Plus::ScrollBarThumb(const RECT & Client) const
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

int CPJ64Plus::ScrollBarHitTest(int X, int Y, const RECT & Client) const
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

void CPJ64Plus::DrawScrollBar(HDC hdc, const RECT & rc)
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

// Small dark tooltip shown under the hovered top-bar control.
void CPJ64Plus::DrawTooltip(HDC hdc, const RECT & rc)
{
    if (m_HoverHint.empty())
    {
        return;
    }

    float Scale = ShellScale();
    HGDIOBJ OldFont = SelectObject(hdc, m_SmallFont);
    SetBkMode(hdc, TRANSPARENT);

    SIZE Text = {0, 0};
    GetTextExtentPoint32W(hdc, m_HoverHint.c_str(), (int)m_HoverHint.length(), &Text);

    int PadX = Scaled(8, Scale);
    int PadY = Scaled(4, Scale);
    int Offset = Scaled(5, Scale);
    int Edge = Scaled(4, Scale);
    int Width = Text.cx + PadX * 2;
    int Height = Text.cy + PadY * 2;

    int Left = m_HoverHintAnchor.left + (m_HoverHintAnchor.right - m_HoverHintAnchor.left - Width) / 2;
    Left = ShellMax(Edge, ShellMin(Left, (int)rc.right - Width - Edge));
    int Top = m_HoverHintAnchor.bottom + Offset;
    if (Top + Height > rc.bottom - Edge)
    {
        Top = m_HoverHintAnchor.top - Offset - Height;
    }

    RECT Box = {Left, Top, Left + Width, Top + Height};
    FillRect(hdc, &Box, m_WellBrush);
    FrameRect(hdc, &Box, m_BorderBrush);

    RECT TextRect = Box;
    TextRect.left += PadX;
    TextRect.right -= PadX;
    SetTextColor(hdc, ShellColor_Text());
    DrawTextW(hdc, m_HoverHint.c_str(), (int)m_HoverHint.length(), &TextRect,
              DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);

    SelectObject(hdc, OldFont);
}

void CPJ64Plus::DrawRebuildProgress(HDC hdc, const RECT & rc)
{
    int Total = 0, Queued = 0, Done = 0, Found = 0;
    bool Active = false, Finished = false;
    EnterCriticalSection(&m_CoverLock);
    Active = m_RebuildActive;
    Finished = m_RebuildFinished;
    Total = m_RebuildTotal;
    Queued = m_RebuildQueued;
    Done = m_RebuildDone;
    Found = m_RebuildFound;
    LeaveCriticalSection(&m_CoverLock);

    if (!Active && !Finished)
    {
        return;
    }

    float Scale = ShellScale();
    int Width = ShellMin(Scaled(420, Scale), (int)(rc.right - Scaled(48, Scale)));
    int Height = Scaled(78, Scale);
    int Left = (rc.right - Width) / 2;
    int Top = rc.bottom - Height - Scaled(28, Scale);
    RECT Box = {Left, Top, Left + Width, Top + Height};

    // Opaque card so tiles and table rows do not bleed through the progress.
    FillRect(hdc, &Box, m_SurfaceBrush);
    FrameRect(hdc, &Box, m_BorderBrush);

    int PadX = Scaled(18, Scale);
    int PadY = Scaled(12, Scale);
    int TitleHeight = Scaled(22, Scale);

    HGDIOBJ OldFont = SelectObject(hdc, m_UiFont != nullptr ? m_UiFont : GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, ShellColor_Text());

    std::wstring Title = wGS(MSG_REBUILD_COVERS_PROGRESS);
    RECT TitleRect = {Box.left + PadX, Box.top + PadY, Box.right - PadX, Box.top + PadY + TitleHeight};
    DrawTextW(hdc, Title.c_str(), (int)Title.length(), &TitleRect,
              DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);

    int BarHeight = Scaled(6, Scale);
    int BarTop = Box.top + Height - PadY - BarHeight;
    RECT Track = {Box.left + PadX, BarTop, Box.right - PadX, BarTop + BarHeight};
    FillRect(hdc, &Track, m_WellBrush);

    int Denominator = Queued > 0 ? Queued : 1;
    int Clamped = Done < 0 ? 0 : (Done > Denominator ? Denominator : Done);
    if (Finished)
    {
        // Nothing to look up still means an empty bar, not a full one.
        Clamped = Queued > 0 ? Denominator : 0;
    }
    if (Clamped > 0)
    {
        RECT Fill = Track;
        long long Span = (long long)(Track.right - Track.left) * Clamped / Denominator;
        Fill.right = Track.left + (int)Span;
        FillRect(hdc, &Fill, m_AccentBrush);
    }

    SelectObject(hdc, m_SmallFont != nullptr ? m_SmallFont : GetStockObject(DEFAULT_GUI_FONT));
    SetTextColor(hdc, ShellColor_Muted());
    std::wstring Detail;
    if (Finished)
    {
        Detail = stdstr_f(GS(MSG_REBUILD_COVERS_DONE), Found, Total).ToUTF16();
    }
    else
    {
        Detail = stdstr_f(GS(MSG_REBUILD_COVERS_SCAN), Done, Queued).ToUTF16();
    }
    RECT DetailRect = {Box.left + PadX, TitleRect.bottom, Box.right - PadX, BarTop - Scaled(4, Scale)};
    DrawTextW(hdc, Detail.c_str(), (int)Detail.length(), &DetailRect,
              DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);

    SelectObject(hdc, OldFont);
}

void CPJ64Plus::OnPaint(HDC hdc)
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
    DrawContent(MemDC, rc);
    DrawRebuildProgress(MemDC, rc);
    DrawTooltip(MemDC, rc);

    BitBlt(hdc, 0, 0, rc.right, rc.bottom, MemDC, 0, 0, SRCCOPY);

    SelectObject(MemDC, OldBitmap);
    DeleteObject(MemBitmap);
    DeleteDC(MemDC);
}

int CPJ64Plus::TileAt(int X, int Y) const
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

int CPJ64Plus::RowAt(int X, int Y) const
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

CPJ64Plus::SHELL_HIT CPJ64Plus::HitTest(int X, int Y, const RECT & Client) const
{
    if (m_ViewMode == ShellView_Table && HeaderAt(X, Y) >= 0)
    {
        return Hit_Header;
    }
    if (RegionAt(X, Y) >= 0)
    {
        return Hit_Region;
    }
    if (CoverStyleAt(X, Y) >= 0)
    {
        return Hit_CoverStyle;
    }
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
    if (PtInRect(&m_ViewLargeRect, POINT{X, Y}))
    {
        return Hit_ViewGridLarge;
    }
    if (PtInRect(&m_ViewCompactRect, POINT{X, Y}))
    {
        return Hit_ViewGridCompact;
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

    if (SectionAt(X, Y) >= 0)
    {
        return Hit_Section;
    }

    int Item = m_ViewMode == ShellView_Table ? RowAt(X, Y) : TileAt(X, Y);
    if (Item >= 0)
    {
        const RECT * FavoriteRect = nullptr;
        const RECT * PlayTimeRect = nullptr;
        const RECT * FileRect = nullptr;
        if (m_ViewMode == ShellView_Table && Item < (int)m_Rows.size())
        {
            FavoriteRect = &m_Rows[Item].FavoriteIconRect;
            PlayTimeRect = &m_Rows[Item].PlayTimeRect;
            FileRect = &m_Rows[Item].FileIconRect;
        }
        else if (Item < (int)m_Tiles.size())
        {
            FavoriteRect = &m_Tiles[Item].FavoriteIconRect;
            PlayTimeRect = &m_Tiles[Item].PlayTimeIconRect;
            FileRect = &m_Tiles[Item].FileIconRect;
        }
        if (PlayTimeRect != nullptr && !IsRectEmpty(PlayTimeRect) && PtInRect(PlayTimeRect, POINT{X, Y}))
        {
            return Hit_PlayTime;
        }
        if (FileRect != nullptr && !IsRectEmpty(FileRect) && PtInRect(FileRect, POINT{X, Y}))
        {
            return Hit_File;
        }
        if (FavoriteRect != nullptr && !IsRectEmpty(FavoriteRect) && PtInRect(FavoriteRect, POINT{X, Y}))
        {
            return Hit_Favorite;
        }
        return Hit_Item;
    }
    return Hit_None;
}

int CPJ64Plus::SectionAt(int X, int Y) const
{
    for (int i = 0; i < Section_Count; i++)
    {
        if (PtInRect(&m_SectionRects[i], POINT{X, Y}))
        {
            return i;
        }
    }
    return -1;
}

int CPJ64Plus::RegionAt(int X, int Y) const
{
    for (int i = 0; i < ShellRegion_Count; i++)
    {
        if (PtInRect(&m_RegionSegments[i], POINT{X, Y}))
        {
            return ShellRegionOrder[i];
        }
    }
    return -1;
}

int CPJ64Plus::CoverStyleAt(int X, int Y) const
{
    for (int i = 0; i < CoverStyle_Count; i++)
    {
        if (PtInRect(&m_CoverSegments[i], POINT{X, Y}))
        {
            return i;
        }
    }
    return -1;
}

int CPJ64Plus::HeaderAt(int X, int Y) const
{
    for (int i = 0; i < Column_Count; i++)
    {
        if (PtInRect(&m_HeaderRects[i], POINT{X, Y}))
        {
            return i;
        }
    }
    return -1;
}

void CPJ64Plus::SetViewMode(int View)
{
    if (View < 0 || View >= ShellView_Count || View == m_ViewMode)
    {
        return;
    }
    m_ViewMode = View;
    UISettingsSaveDword(UserInterface_ShellViewMode, (uint32_t)View);
    m_HoverTile = -1;
    m_HoverSection = -1;
    m_HoverHit = Hit_None;
    SetSearchFocus(false);
    BuildView();
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CPJ64Plus::SetGridZoom(int Zoom)
{
    if (Zoom < 0 || Zoom >= GridZoom_Count || Zoom == m_GridZoom)
    {
        return;
    }
    m_GridZoom = Zoom;
    UISettingsSaveDword(UserInterface_ShellGridZoom, (uint32_t)Zoom);
    m_HoverTile = -1;
    BuildView();
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CPJ64Plus::SetSearchFocus(bool Focus)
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

void CPJ64Plus::SetRegionFilter(int Region)
{
    if (Region < 0 || Region >= ShellRegion_Count)
    {
        return;
    }
    m_RegionFilter = Region;
    UISettingsSaveDword(UserInterface_ShellRegionFilter, (uint32_t)Region);
}

void CPJ64Plus::SetCoverStyle(int Style)
{
    if (Style < 0 || Style >= CoverStyle_Count || Style == m_CoverStyle)
    {
        return;
    }
    SetSearchFocus(false);
    InterlockedIncrement(&m_CoverGeneration);

    DWORD CoverCount = 0;
    ULARGE_INTEGER LatestWrite;
    CoverDirectoryStamp(CoverCount, LatestWrite);

    // Persist the current set first, then release its thumbnails and load the
    // other cache. Switching is a rare, deliberate action, so the disk read
    // here is preferable to showing the wrong artwork in the meantime. The
    // cache lock keeps the worker from reading bitmaps that are being freed.
    EnterCriticalSection(&m_CacheLock);
    SaveCoverCache(CoverCount, LatestWrite);

    EnterCriticalSection(&m_CoverLock);
    for (COVER_MAP::iterator itr = m_Covers.begin(); itr != m_Covers.end(); itr++)
    {
        if (itr->second.Bitmap != nullptr)
        {
            DeleteObject(itr->second.Bitmap);
        }
    }
    m_Covers.clear();
    m_CoverRequests.clear();
    m_CoverCacheDirty = false;
    m_CoverIndexBuilt = false;

    // Switching the set replaces the whole queue, so any running rebuild no
    // longer matches its counters. Treat the switch as taking over.
    m_RebuildActive = false;
    m_RebuildFinished = false;
    if (m_hWnd != nullptr)
    {
        KillTimer(m_hWnd, REBUILD_TIMER_ID);
    }
    LeaveCriticalSection(&m_CoverLock);

    m_CoverStyle = Style;
    UISettingsSaveDword(UserInterface_ShellCoverStyle, (uint32_t)Style);

    LoadCoverCache(CoverCount, LatestWrite);
    LeaveCriticalSection(&m_CacheLock);

    if (m_CoverLoaderStarted)
    {
        QueueAllCovers();
    }
    m_HoverCoverStyle = -1;
    BuildView();
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CPJ64Plus::SetSortColumn(int Column)
{
    if (Column < 0 || Column >= Column_Count)
    {
        return;
    }
    if (Column == m_SortColumn)
    {
        m_SortAscending = !m_SortAscending;
    }
    else
    {
        m_SortColumn = Column;
        m_SortAscending = true;
    }
    m_ScrollY = 0;
    BuildView();
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CPJ64Plus::SetSection(int Section)
{
    if (Section < 0 || Section >= Section_Count || Section == m_Section)
    {
        return;
    }
    m_Section = Section;
    UISettingsSaveDword(UserInterface_ShellSection, (uint32_t)Section);
    m_Cursor = 0;
    m_ScrollY = 0;
    m_HoverTile = -1;
    m_HoverHit = Hit_None;
    SetSearchFocus(false);
    BuildView();
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CPJ64Plus::LoadFavorites(void)
{
    m_Favorites.clear();

    uint32_t Count = UISettingsLoadDword(UserInterface_ShellFavoriteCount);
    for (uint32_t i = 0; i < Count; i++)
    {
        std::string Favorite = UISettingsLoadStringIndex(UserInterface_ShellFavoriteIndex, (int32_t)i);
        if (!Favorite.empty())
        {
            m_Favorites.push_back(Favorite);
        }
    }
}

void CPJ64Plus::SaveFavorites(void) const
{
    uint32_t PreviousCount = UISettingsLoadDword(UserInterface_ShellFavoriteCount);
    UISettingsSaveDword(UserInterface_ShellFavoriteCount, (uint32_t)m_Favorites.size());
    for (size_t i = 0; i < m_Favorites.size(); i++)
    {
        UISettingsSaveStringIndex(UserInterface_ShellFavoriteIndex, (int32_t)i, m_Favorites[i]);
    }
    for (size_t i = m_Favorites.size(); i < PreviousCount; i++)
    {
        UISettingsDeleteSettingIndex(UserInterface_ShellFavoriteIndex, (int32_t)i);
    }
}

bool CPJ64Plus::IsFavorite(const CRomList::ROM_INFO * Info) const
{
    if (Info == nullptr)
    {
        return false;
    }
    for (size_t i = 0; i < m_Favorites.size(); i++)
    {
        if (_stricmp(m_Favorites[i].c_str(), Info->szFullFileName) == 0)
        {
            return true;
        }
    }
    return false;
}

void CPJ64Plus::ToggleFavorite(const CRomList::ROM_INFO * Info)
{
    if (Info == nullptr)
    {
        return;
    }

    bool Removed = false;
    for (size_t i = 0; i < m_Favorites.size(); i++)
    {
        if (_stricmp(m_Favorites[i].c_str(), Info->szFullFileName) == 0)
        {
            m_Favorites.erase(m_Favorites.begin() + i);
            Removed = true;
            break;
        }
    }
    if (!Removed)
    {
        m_Favorites.push_back(Info->szFullFileName);
    }

    SaveFavorites();
    m_HoverTile = -1;
    m_HoverHit = Hit_None;
    if (m_Section == Section_Favorites || m_SortColumn == Column_Favorite)
    {
        BuildView();
    }
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CPJ64Plus::ApplyFilters(bool ResetScroll)
{
    if (ResetScroll)
    {
        m_ScrollY = 0;
    }
    BuildView();
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CPJ64Plus::ClearSearch(void)
{
    m_SearchText.clear();
    m_Caret = 0;
    // The region filter is deliberately left alone; ALL is the region reset.
    ApplyFilters();
}

void CPJ64Plus::SelectCursor(int Index)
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

void CPJ64Plus::MoveCursor(int Delta)
{
    SelectCursor(m_Cursor + Delta);
}

std::string CPJ64Plus::SelectedRomPath(void) const
{
    if (m_Cursor < 0 || m_Cursor >= (int)m_VisibleRoms.size())
    {
        return std::string();
    }
    const CRomList::ROM_INFO * Info = m_RomBrowser.RomInfo(m_VisibleRoms[m_Cursor]);
    return Info != nullptr ? std::string(Info->szFullFileName) : std::string();
}

void CPJ64Plus::LaunchSelected(void)
{
    SetSearchFocus(false);
    if (m_Cursor < 0 || m_Cursor >= (int)m_VisibleRoms.size())
    {
        return;
    }
    m_RomBrowser.LaunchRom(m_VisibleRoms[m_Cursor]);
}

namespace
{
struct PLAY_STATS_DATA
{
    std::wstring Game;
    std::wstring Total;
    std::wstring Launches;
    std::wstring FirstDuration;
    std::wstring FirstStart;
    std::wstring FirstEnd;
    std::wstring LastDuration;
    std::wstring LastStart;
    std::wstring LastEnd;
    std::wstring LongestDuration;
    std::wstring LongestStart;
    std::wstring LongestEnd;
    std::vector<uint64_t> RecentRuns;
    std::vector<RECT> HistoryBars;
    RECT HistoryRect;
    RECT HistoryPlot;
    uint64_t HistoryMax;
    int HistorySlot;
    int ActiveTab;
    int HoveredBar;
    HWND List;
    HBITMAP Cover;
    RECT CoverRect;
    HFONT BoldFont;
};

std::wstring StatsValue(const std::string & Text)
{
    return Text.empty() ? std::wstring(L"\x2014") : ToWide(Text.c_str());
}

void AddPlayStatsRow(HWND List, int Index, const wchar_t * Label, const std::wstring & Duration,
                     const std::wstring & Start, const std::wstring & End)
{
    LVITEM Item;
    memset(&Item, 0, sizeof(Item));
    Item.mask = LVIF_TEXT;
    Item.iItem = Index;
    Item.iSubItem = 0;
    Item.pszText = (LPWSTR)Label;
    ListView_InsertItem(List, &Item);
    ListView_SetItemText(List, Index, 1, (LPWSTR)Duration.c_str());
    ListView_SetItemText(List, Index, 2, (LPWSTR)Start.c_str());
    ListView_SetItemText(List, Index, 3, (LPWSTR)End.c_str());
}

// The native list view header has no dark visual style, so it paints a light
// strip above the themed rows. Draw the column titles ourselves and skip the
// header's own paint.
void PaintStatsHeader(HWND Header, HDC hdc)
{
    RECT Client;
    GetClientRect(Header, &Client);
    if (Client.right <= 0 || Client.bottom <= 0)
    {
        return;
    }

    HDC Buffer = CreateCompatibleDC(hdc);
    HBITMAP Bitmap = CreateCompatibleBitmap(hdc, Client.right, Client.bottom);
    HGDIOBJ OldBitmap = SelectObject(Buffer, Bitmap);

    FillRect(Buffer, &Client, PJ64PlusTheme::SurfaceBrush());

    HFONT Font = (HFONT)SendMessageW(Header, WM_GETFONT, 0, 0);
    HGDIOBJ OldFont = Font != nullptr ? SelectObject(Buffer, Font) : nullptr;
    SetBkMode(Buffer, TRANSPARENT);
    SetTextColor(Buffer, PJ64PlusTheme::Muted);

    const int Count = Header_GetItemCount(Header);
    for (int i = 0; i < Count; i++)
    {
        RECT Item;
        if (!Header_GetItemRect(Header, i, &Item))
        {
            continue;
        }

        wchar_t Text[128];
        Text[0] = 0;
        HDITEMW Info;
        memset(&Info, 0, sizeof(Info));
        Info.mask = HDI_TEXT;
        Info.pszText = Text;
        Info.cchTextMax = (int)(sizeof(Text) / sizeof(Text[0]));
        SendMessageW(Header, HDM_GETITEMW, (WPARAM)i, (LPARAM)&Info);

        RECT Label = Item;
        Label.left += 8;
        Label.right -= 4;
        DrawTextW(Buffer, Text, -1, &Label,
                  DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);

        if (i + 1 < Count)
        {
            RECT Divider = Item;
            Divider.left = Divider.right - 1;
            FillRect(Buffer, &Divider, PJ64PlusTheme::BorderBrush());
        }
    }

    RECT Bottom = Client;
    Bottom.top = ShellMax(0L, Bottom.bottom - 1);
    FillRect(Buffer, &Bottom, PJ64PlusTheme::BorderBrush());

    if (OldFont != nullptr)
    {
        SelectObject(Buffer, OldFont);
    }
    BitBlt(hdc, 0, 0, Client.right, Client.bottom, Buffer, 0, 0, SRCCOPY);
    SelectObject(Buffer, OldBitmap);
    DeleteObject(Bitmap);
    DeleteDC(Buffer);
}

LRESULT CALLBACK StatsHeaderProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam,
                                 UINT_PTR /*uIDSubclass*/, DWORD_PTR /*dwRefData*/)
{
    switch (uMsg)
    {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
    {
        PAINTSTRUCT Paint;
        HDC hdc = BeginPaint(hWnd, &Paint);
        PaintStatsHeader(hWnd, hdc);
        EndPaint(hWnd, &Paint);
        return 0;
    }
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// The cover is painted on the dialog itself, above the statistics table.
void PaintPlayStats(HDC hdc, const PLAY_STATS_DATA * Data)
{
    if (Data == nullptr)
    {
        return;
    }

    RECT Well = Data->CoverRect;
    FillRect(hdc, &Well, PJ64PlusTheme::SurfaceBrush());
    if (Data->Cover != nullptr)
    {
        PaintCoverFitted(hdc, Data->Cover, Well);
    }
    FrameRect(hdc, &Well, PJ64PlusTheme::BorderBrush());
}

const COLORREF HistoryBarHover = RGB(0x5A, 0xD8, 0xC6);

// Lay out the history chart once per dialog so the hover hit-test and the
// painter use exactly the same bar rectangles.
void LayoutPlayHistory(PLAY_STATS_DATA * Data)
{
    Data->HistoryBars.clear();
    Data->HistoryMax = 0;
    Data->HistorySlot = 0;
    Data->HoveredBar = -1;

    RECT Plot = Data->HistoryRect;
    Plot.left += 60;
    Plot.right -= 10;
    Plot.top += 10;
    Plot.bottom -= 18;
    if (Plot.right <= Plot.left || Plot.bottom <= Plot.top)
    {
        return;
    }
    Data->HistoryPlot = Plot;

    for (size_t i = 0; i < Data->RecentRuns.size(); i++)
    {
        if (Data->RecentRuns[i] > Data->HistoryMax)
        {
            Data->HistoryMax = Data->RecentRuns[i];
        }
    }
    if (Data->RecentRuns.empty() || Data->HistoryMax == 0)
    {
        return;
    }

    const int Count = (int)Data->RecentRuns.size();
    const int Slot = ShellMax(1, (int)(Plot.right - Plot.left) / Count);
    int BarWidth = Slot - ShellMax(2, Slot / 4);
    if (BarWidth < 2)
    {
        BarWidth = 2;
    }
    if (BarWidth > 30)
    {
        BarWidth = 30;
    }
    const int Span = Plot.bottom - Plot.top - 1;

    Data->HistorySlot = Slot;
    for (int i = 0; i < Count; i++)
    {
        int BarHeight = (int)((Data->RecentRuns[i] * (uint64_t)Span) / Data->HistoryMax);
        if (BarHeight < 2)
        {
            BarHeight = 2;
        }
        RECT Bar;
        Bar.left = Plot.left + i * Slot + (Slot - BarWidth) / 2;
        Bar.right = Bar.left + BarWidth;
        Bar.top = Plot.bottom - BarHeight;
        Bar.bottom = Plot.bottom;
        Data->HistoryBars.push_back(Bar);
    }
}

// Draws the most recent sessions as a column chart. Older runs are on the
// left, the newest run is on the right; hovering a column shows the exact
// duration of that session.
void PaintPlayHistory(HDC hdc, const PLAY_STATS_DATA * Data, HFONT Font)
{
    const RECT & Chart = Data->HistoryRect;
    FillRect(hdc, &Chart, PJ64PlusTheme::SurfaceBrush());
    FrameRect(hdc, &Chart, PJ64PlusTheme::BorderBrush());

    HGDIOBJ OldFont = Font != nullptr ? SelectObject(hdc, Font) : nullptr;
    SetBkMode(hdc, TRANSPARENT);

    if (Data->RecentRuns.empty() || Data->HistoryMax == 0)
    {
        RECT Empty = Chart;
        SetTextColor(hdc, PJ64PlusTheme::Muted);
        DrawTextW(hdc, L"No individual sessions recorded yet.", -1, &Empty,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        if (OldFont != nullptr)
        {
            SelectObject(hdc, OldFont);
        }
        return;
    }

    const RECT & Plot = Data->HistoryPlot;

    // Guides at zero, half and the longest session, with their durations in
    // the left margin.
    std::wstring TopLabel = ToWide(CPlayTime::Format(Data->HistoryMax).c_str());
    std::wstring MidLabel;
    if (Data->HistoryMax / 2 > 0)
    {
        MidLabel = ToWide(CPlayTime::Format(Data->HistoryMax / 2).c_str());
    }

    const wchar_t * AxisText[3] = {TopLabel.c_str(), MidLabel.c_str(), L"0"};
    const int AxisY[3] = {Plot.top, (Plot.top + Plot.bottom) / 2, Plot.bottom};
    SetTextColor(hdc, PJ64PlusTheme::Muted);
    for (int i = 0; i < 3; i++)
    {
        RECT Line = {Plot.left, AxisY[i], Plot.right, AxisY[i] + 1};
        FillRect(hdc, &Line, i == 2 ? PJ64PlusTheme::BorderBrush() : PJ64PlusTheme::TickBrush());

        RECT Label = {Chart.left + 4, AxisY[i] - 8, Plot.left - 8, AxisY[i] + 8};
        DrawTextW(hdc, AxisText[i], -1, &Label,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    for (size_t i = 0; i < Data->HistoryBars.size(); i++)
    {
        HBRUSH Fill = CreateSolidBrush((int)i == Data->HoveredBar ? HistoryBarHover : PJ64PlusTheme::Accent);
        FillRect(hdc, &Data->HistoryBars[i], Fill);
        DeleteObject(Fill);
    }

    // Session numbers under the columns; only when the columns are wide
    // enough, otherwise just the oldest and newest.
    for (size_t i = 0; i < Data->HistoryBars.size(); i++)
    {
        const bool Show = Data->HistorySlot >= 14 || i == 0 || i + 1 == Data->HistoryBars.size();
        if (!Show)
        {
            continue;
        }
        const int Center = (Data->HistoryBars[i].left + Data->HistoryBars[i].right) / 2;
        RECT Label = {Center - 12, Plot.bottom + 2, Center + 12, Chart.bottom - 1};
        std::wstring Number = ToWide(stdstr_f("%d", (int)i + 1).c_str());
        DrawTextW(hdc, Number.c_str(), -1, &Label, DT_CENTER | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
    }

    if (Data->HoveredBar >= 0 && Data->HoveredBar < (int)Data->RecentRuns.size())
    {
        const RECT & Bar = Data->HistoryBars[Data->HoveredBar];
        std::wstring Text = ToWide(stdstr_f("Run %d", Data->HoveredBar + 1).c_str());
        Text += L"   ";
        Text += ToWide(CPlayTime::FormatWithSeconds(Data->RecentRuns[Data->HoveredBar]).c_str());

        RECT Measure = {0, 0, 400, 40};
        DrawTextW(hdc, Text.c_str(), -1, &Measure, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);

        const int Width = Measure.right + 12;
        const int Height = Measure.bottom + 6;
        int Left = (Bar.left + Bar.right) / 2 - Width / 2;
        if (Left < Chart.left + 4)
        {
            Left = Chart.left + 4;
        }
        if (Left + Width > Chart.right - 4)
        {
            Left = Chart.right - 4 - Width;
        }
        int Top = Bar.top - Height - 3;
        if (Top < Chart.top + 3)
        {
            Top = Chart.top + 3;
        }

        RECT Box = {Left, Top, Left + Width, Top + Height};
        FillRect(hdc, &Box, PJ64PlusTheme::BackgroundBrush());
        FrameRect(hdc, &Box, PJ64PlusTheme::BorderBrush());
        SetTextColor(hdc, PJ64PlusTheme::Text);
        DrawTextW(hdc, Text.c_str(), -1, &Box,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    if (OldFont != nullptr)
    {
        SelectObject(hdc, OldFont);
    }
}

void SelectStatsTab(HWND hDlg, PLAY_STATS_DATA * Data, int Tab)
{
    if (Data == nullptr)
    {
        return;
    }
    if (Tab < 0)
    {
        Tab = 0;
    }
    if (Tab > 1)
    {
        Tab = 1;
    }
    Data->ActiveTab = Tab;
    Data->HoveredBar = -1;
    if (Data->List != nullptr)
    {
        ShowWindow(Data->List, Tab == 0 ? SW_SHOW : SW_HIDE);
    }
    InvalidateRect(hDlg, &Data->HistoryRect, TRUE);
}

INT_PTR CALLBACK PlayStatsProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        PJ64PlusTheme::SetDarkCaption(hDlg);
        PJ64PlusTheme::ThemeDialog(hDlg);

        PLAY_STATS_DATA * Data = (PLAY_STATS_DATA *)lParam;
        SetWindowLongPtrW(hDlg, DWLP_USER, (LONG_PTR)Data);
        SetDlgItemTextW(hDlg, IDC_STATS_GAME, Data->Game.c_str());

        // The game name is a centred static; make it bold in the dialog font's
        // size so it matches the shell's headings.
        LOGFONTW LogFont;
        memset(&LogFont, 0, sizeof(LogFont));
        HFONT Font = (HFONT)SendMessageW(hDlg, WM_GETFONT, 0, 0);
        if (Font != nullptr && GetObjectW(Font, sizeof(LogFont), &LogFont) > 0)
        {
            int Height = LogFont.lfHeight < 0 ? -LogFont.lfHeight : LogFont.lfHeight;
            Data->BoldFont = CreateThemeFont(Height, FW_SEMIBOLD);
            if (Data->BoldFont != nullptr)
            {
                SendDlgItemMessageW(hDlg, IDC_STATS_GAME, WM_SETFONT, (WPARAM)Data->BoldFont, TRUE);
            }
        }

        RECT Cover = {124, 8, 236, 78};
        MapDialogRect(hDlg, &Cover);
        Data->CoverRect = Cover;

        HWND List = GetDlgItem(hDlg, IDC_STATS_LIST);
        ListView_SetExtendedListViewStyle(List, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);

        RECT ListRect = {0, 0, 0, 0};
        GetClientRect(List, &ListRect);
        int Width = ShellMax(1, (int)(ListRect.right - ListRect.left));

        const wchar_t * Labels[4] = {L"Statistic", L"Duration", L"Start", L"End"};
        const int Percent[4] = {28, 18, 27, 27};
        for (int i = 0; i < 4; i++)
        {
            LVCOLUMN Column;
            memset(&Column, 0, sizeof(Column));
            Column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
            Column.pszText = (LPWSTR)Labels[i];
            Column.cx = Width * Percent[i] / 100;
            Column.iSubItem = i;
            ListView_InsertColumn(List, i, &Column);
        }

        AddPlayStatsRow(List, 0, L"Longest run", Data->LongestDuration, Data->LongestStart, Data->LongestEnd);
        AddPlayStatsRow(List, 1, L"First run", Data->FirstDuration, Data->FirstStart, Data->FirstEnd);
        AddPlayStatsRow(List, 2, L"Last run", Data->LastDuration, Data->LastStart, Data->LastEnd);
        AddPlayStatsRow(List, 3, L"Total play time", Data->Total, std::wstring(), std::wstring());
        AddPlayStatsRow(List, 4, L"Launched", Data->Launches, std::wstring(), std::wstring());

        // Two tabs: the summary table and the run history chart. The chart is
        // painted by the dialog itself, so the table is hidden while it shows.
        HWND Tabs = GetDlgItem(hDlg, IDC_STATS_TABS);
        TCITEMW TabItem;
        memset(&TabItem, 0, sizeof(TabItem));
        TabItem.mask = TCIF_TEXT;
        TabItem.pszText = (LPWSTR)L"Summary";
        TabCtrl_InsertItem(Tabs, 0, &TabItem);
        TabItem.pszText = (LPWSTR)L"History";
        TabCtrl_InsertItem(Tabs, 1, &TabItem);
        TabCtrl_SetCurSel(Tabs, 0);

        // Trim the tab control to the height of its tab strip; the page area
        // is drawn by this dialog instead of by the tab control.
        RECT TabItemRect;
        RECT TabWindow;
        if (TabCtrl_GetItemRect(Tabs, 0, &TabItemRect) && GetWindowRect(Tabs, &TabWindow))
        {
            SetWindowPos(Tabs, nullptr, 0, 0, TabWindow.right - TabWindow.left,
                         TabItemRect.bottom, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
            InvalidateRect(Tabs, nullptr, TRUE);
        }

        RECT History = {10, 112, 350, 192};
        MapDialogRect(hDlg, &History);
        Data->HistoryRect = History;
        Data->List = List;
        Data->ActiveTab = 0;
        LayoutPlayHistory(Data);

        HWND Header = (HWND)SendMessageW(List, LVM_GETHEADER, 0, 0);
        if (Header != nullptr)
        {
            SetWindowSubclass(Header, StatsHeaderProc, 9, 0);
            InvalidateRect(Header, nullptr, TRUE);
        }
        return TRUE;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == IDC_CLOSE_BUTTON || LOWORD(wParam) == IDCANCEL || LOWORD(wParam) == IDOK)
        {
            EndDialog(hDlg, 0);
            return TRUE;
        }
        break;
    case WM_NOTIFY:
    {
        LPNMHDR Header = (LPNMHDR)lParam;
        if (Header != nullptr && Header->idFrom == IDC_STATS_TABS && Header->code == TCN_SELCHANGE)
        {
            PLAY_STATS_DATA * Data = (PLAY_STATS_DATA *)GetWindowLongPtrW(hDlg, DWLP_USER);
            SelectStatsTab(hDlg, Data, TabCtrl_GetCurSel(GetDlgItem(hDlg, IDC_STATS_TABS)));
            return TRUE;
        }
        break;
    }
    case WM_MOUSEMOVE:
    {
        PLAY_STATS_DATA * Data = (PLAY_STATS_DATA *)GetWindowLongPtrW(hDlg, DWLP_USER);
        if (Data != nullptr && Data->ActiveTab == 1)
        {
            POINT Point;
            Point.x = (LONG)(short)LOWORD(lParam);
            Point.y = (LONG)(short)HIWORD(lParam);

            int Hover = -1;
            if (PtInRect(&Data->HistoryRect, Point))
            {
                for (size_t i = 0; i < Data->HistoryBars.size(); i++)
                {
                    if (PtInRect(&Data->HistoryBars[i], Point))
                    {
                        Hover = (int)i;
                        break;
                    }
                }
            }
            if (Hover != Data->HoveredBar)
            {
                Data->HoveredBar = Hover;
                InvalidateRect(hDlg, &Data->HistoryRect, FALSE);
            }

            TRACKMOUSEEVENT Track;
            memset(&Track, 0, sizeof(Track));
            Track.cbSize = sizeof(Track);
            Track.dwFlags = TME_LEAVE;
            Track.hwndTrack = hDlg;
            TrackMouseEvent(&Track);
        }
        break;
    }
    case WM_MOUSELEAVE:
    {
        PLAY_STATS_DATA * Data = (PLAY_STATS_DATA *)GetWindowLongPtrW(hDlg, DWLP_USER);
        if (Data != nullptr && Data->HoveredBar >= 0)
        {
            Data->HoveredBar = -1;
            InvalidateRect(hDlg, &Data->HistoryRect, FALSE);
        }
        return TRUE;
    }
    case WM_PAINT:
    {
        PAINTSTRUCT Paint;
        HDC hdc = BeginPaint(hDlg, &Paint);
        PLAY_STATS_DATA * Data = (PLAY_STATS_DATA *)GetWindowLongPtrW(hDlg, DWLP_USER);
        PaintPlayStats(hdc, Data);
        if (Data != nullptr && Data->ActiveTab == 1)
        {
            HFONT Font = (HFONT)SendMessageW(hDlg, WM_GETFONT, 0, 0);
            PaintPlayHistory(hdc, Data, Font);
        }
        EndPaint(hDlg, &Paint);
        return TRUE;
    }
    case WM_NCDESTROY:
    {
        PLAY_STATS_DATA * Data = (PLAY_STATS_DATA *)GetWindowLongPtrW(hDlg, DWLP_USER);
        if (Data != nullptr && Data->BoldFont != nullptr)
        {
            DeleteObject(Data->BoldFont);
            Data->BoldFont = nullptr;
        }
        SetWindowLongPtrW(hDlg, DWLP_USER, 0);
        break;
    }
    case WM_CLOSE:
        EndDialog(hDlg, 0);
        return TRUE;
    }
    return FALSE;
}
} // namespace

void CPJ64Plus::ShowPlayStats(int RomIndex)
{
    const CRomList::ROM_INFO * Info = m_RomBrowser.RomInfo(RomIndex);
    if (Info == nullptr)
    {
        return;
    }

    CPlayTime::GAME_STATS Stats;
    if (g_PlayTime != nullptr)
    {
        std::string Ident = CPlayTime::Ident(Info->CRC1, Info->CRC2, Info->Country);
        g_PlayTime->GetGameStats(Ident.c_str(), Stats);
    }

    PLAY_STATS_DATA Data;
    Data.Game = DisplayTitle(Info);
    Data.Total = StatsValue(CPlayTime::Format(Stats.TotalSeconds));
    Data.Launches = StatsValue(stdstr_f("%llux", (unsigned long long)Stats.Launches));
    Data.FirstDuration = StatsValue(CPlayTime::Format(Stats.FirstRunSeconds));
    Data.FirstStart = StatsValue(CPlayTime::FormatTimestamp(Stats.FirstRunStart));
    Data.FirstEnd = StatsValue(CPlayTime::FormatTimestamp(Stats.FirstRunEnd));
    Data.LastDuration = StatsValue(CPlayTime::Format(Stats.LastRunSeconds));
    Data.LastStart = StatsValue(CPlayTime::FormatTimestamp(Stats.LastRunStart));
    Data.LastEnd = StatsValue(CPlayTime::FormatTimestamp(Stats.LastRunEnd));
    Data.LongestDuration = StatsValue(CPlayTime::Format(Stats.LongestRunSeconds));
    Data.LongestStart = StatsValue(CPlayTime::FormatTimestamp(Stats.LongestRunStart));
    Data.LongestEnd = StatsValue(CPlayTime::FormatTimestamp(Stats.LongestRunEnd));
    Data.RecentRuns = Stats.RecentRuns;
    Data.HistoryMax = 0;
    Data.HistorySlot = 0;
    Data.ActiveTab = 0;
    Data.HoveredBar = -1;
    Data.List = nullptr;
    memset(&Data.HistoryRect, 0, sizeof(Data.HistoryRect));
    memset(&Data.HistoryPlot, 0, sizeof(Data.HistoryPlot));
    // The cover is normally already in the shell's cache because the browser
    // shows it in the tiles and the table; LoadCover only queues it otherwise.
    Data.Cover = LoadCover(Info);
    memset(&Data.CoverRect, 0, sizeof(Data.CoverRect));
    Data.BoldFont = nullptr;

    DialogBoxParamW(GetModuleHandle(nullptr), MAKEINTRESOURCEW(IDD_Play_Stats), m_hWnd, PlayStatsProc, (LPARAM)&Data);
}

void CPJ64Plus::OnChar(WPARAM wParam)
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
    ApplyFilters();
}

void CPJ64Plus::OnKeyDown(WPARAM wParam)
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
                ApplyFilters();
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

void CPJ64Plus::UpdateHoverHint(SHELL_HIT Hit, int X, int Y)
{
    std::wstring Hint;
    RECT Anchor = {0, 0, 0, 0};

    switch (Hit)
    {
    case Hit_ViewGridCompact:
        Hint = L"Switch to the compact grid";
        Anchor = m_ViewCompactRect;
        break;
    case Hit_ViewGridLarge:
        Hint = L"Switch to the large grid";
        Anchor = m_ViewLargeRect;
        break;
    case Hit_ViewTable:
        Hint = L"Switch to the table view";
        Anchor = m_ViewTableRect;
        break;
    case Hit_Region:
    {
        int Region = RegionAt(X, Y);
        for (int i = 0; i < ShellRegion_Count; i++)
        {
            if (ShellRegionOrder[i] == Region)
            {
                Anchor = m_RegionSegments[i];
                break;
            }
        }
        switch (Region)
        {
        case RegionAll:
            Hint = L"Show games from all regions";
            break;
        case RegionUSA:
            Hint = L"Show US games only";
            break;
        case RegionEU:
            Hint = L"Show European games only";
            break;
        case RegionJapan:
            Hint = L"Show Japanese games only";
            break;
        default:
            break;
        }
        break;
    }
    case Hit_CoverStyle:
    {
        int Style = CoverStyleAt(X, Y);
        if (Style >= 0 && Style < CoverStyle_Count)
        {
            Anchor = m_CoverSegments[Style];
        }
        Hint = Style == CoverStyle_Box ? L"Show box art covers" : L"Show title art covers";
        break;
    }
    case Hit_Section:
    {
        int Section = SectionAt(X, Y);
        if (Section >= 0 && Section < Section_Count)
        {
            Anchor = m_SectionRects[Section];
        }
        if (Section == Section_Recent)
        {
            Hint = L"Show recently played games";
        }
        else if (Section == Section_Favorites)
        {
            Hint = L"Show your favorite games";
        }
        else
        {
            Hint = L"Show all games in your library";
        }
        break;
    }
    case Hit_SearchClear:
        Hint = L"Clear the search";
        Anchor = m_SearchClearRect;
        break;
    case Hit_Favorite:
    {
        int Item = m_ViewMode == ShellView_Table ? RowAt(X, Y) : TileAt(X, Y);
        const RECT * FavoriteRect = nullptr;
        int RomIndex = -1;
        if (Item >= 0 && m_ViewMode == ShellView_Table && Item < (int)m_Rows.size())
        {
            FavoriteRect = &m_Rows[Item].FavoriteIconRect;
            RomIndex = m_Rows[Item].RomIndex;
        }
        else if (Item >= 0 && Item < (int)m_Tiles.size())
        {
            FavoriteRect = &m_Tiles[Item].FavoriteIconRect;
            RomIndex = m_Tiles[Item].RomIndex;
        }
        const CRomList::ROM_INFO * Info = m_RomBrowser.RomInfo(RomIndex);
        if (FavoriteRect != nullptr && Info != nullptr)
        {
            Hint = IsFavorite(Info) ? L"Remove from favorites" : L"Add to favorites";
            Anchor = *FavoriteRect;
        }
        break;
    }
    case Hit_PlayTime:
    {
        int Item = m_ViewMode == ShellView_Table ? RowAt(X, Y) : TileAt(X, Y);
        const RECT * PlayTimeRect = nullptr;
        int RomIndex = -1;
        if (m_ViewMode == ShellView_Table && Item >= 0 && Item < (int)m_Rows.size())
        {
            PlayTimeRect = &m_Rows[Item].PlayTimeRect;
            RomIndex = m_Rows[Item].RomIndex;
        }
        else if (m_ViewMode != ShellView_Table && Item >= 0 && Item < (int)m_Tiles.size())
        {
            PlayTimeRect = &m_Tiles[Item].PlayTimeIconRect;
            RomIndex = m_Tiles[Item].RomIndex;
        }
        const CRomList::ROM_INFO * Info = m_RomBrowser.RomInfo(RomIndex);
        if (PlayTimeRect != nullptr && Info != nullptr)
        {
            std::string PlayTime = CPlayTime::FormatWithSeconds(PlayTimeSeconds(Info));
            Hint = PlayTime.empty() ? L"No play time recorded yet (click for statistics)"
                                    : L"Total play time: " + ToWide(PlayTime.c_str()) + L" (click for statistics)";
            Anchor = *PlayTimeRect;
        }
        break;
    }
    case Hit_File:
    {
        int Item = m_ViewMode == ShellView_Table ? RowAt(X, Y) : TileAt(X, Y);
        const RECT * FileRect = nullptr;
        int RomIndex = -1;
        if (Item >= 0 && m_ViewMode == ShellView_Table && Item < (int)m_Rows.size())
        {
            FileRect = &m_Rows[Item].FileIconRect;
            RomIndex = m_Rows[Item].RomIndex;
        }
        else if (Item >= 0 && Item < (int)m_Tiles.size())
        {
            FileRect = &m_Tiles[Item].FileIconRect;
            RomIndex = m_Tiles[Item].RomIndex;
        }
        const CRomList::ROM_INFO * Info = m_RomBrowser.RomInfo(RomIndex);
        if (FileRect != nullptr && Info != nullptr)
        {
            Hint = Info->FileName[0] != 0 ? ToWide(Info->FileName) : L"Unknown file name";
            Anchor = *FileRect;
        }
        break;
    }
    case Hit_Item:
    {
        int Item = m_ViewMode == ShellView_Table ? RowAt(X, Y) : TileAt(X, Y);
        const RECT * StatusRect = nullptr;
        int RomIndex = -1;
        if (Item >= 0 && m_ViewMode == ShellView_Table && Item < (int)m_Rows.size())
        {
            StatusRect = &m_Rows[Item].StatusIconRect;
            RomIndex = m_Rows[Item].RomIndex;
        }
        else if (Item >= 0 && Item < (int)m_Tiles.size())
        {
            StatusRect = &m_Tiles[Item].StatusIconRect;
            RomIndex = m_Tiles[Item].RomIndex;
        }
        if (StatusRect != nullptr && !IsRectEmpty(StatusRect) && PtInRect(StatusRect, POINT{X, Y}))
        {
            const CRomList::ROM_INFO * Info = m_RomBrowser.RomInfo(RomIndex);
            if (Info != nullptr)
            {
                Hint = Info->Status[0] != 0 ? ToWide(Info->Status) : L"Unknown";
                Anchor = *StatusRect;
            }
        }
        break;
    }
    default:
        break;
    }

    if (Hint.empty())
    {
        if (m_hWnd != nullptr)
        {
            KillTimer(m_hWnd, HINT_TIMER_ID);
        }
        bool WasShowing = !m_HoverHint.empty();
        m_HoverHint.clear();
        m_PendingHint.clear();
        m_PendingHintAnchor = RECT{0, 0, 0, 0};
        if (WasShowing)
        {
            InvalidateRect(m_hWnd, nullptr, TRUE);
        }
        return;
    }

    if (Hint == m_HoverHint)
    {
        // Already showing this tooltip; keep its anchor current.
        m_HoverHintAnchor = Anchor;
        return;
    }
    if (Hint == m_PendingHint)
    {
        // Same target is still waiting out the delay.
        m_PendingHintAnchor = Anchor;
        return;
    }

    bool WasShowing = !m_HoverHint.empty();
    m_PendingHint = Hint;
    m_PendingHintAnchor = Anchor;

    // Moved to a different control: hide any visible tooltip and restart the delay.
    if (WasShowing)
    {
        m_HoverHint.clear();
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
    SetTimer(m_hWnd, HINT_TIMER_ID, HINT_DELAY_MS, nullptr);
}

void CPJ64Plus::OnHintTimer(void)
{
    if (m_hWnd != nullptr)
    {
        KillTimer(m_hWnd, HINT_TIMER_ID);
    }
    if (m_PendingHint.empty())
    {
        return;
    }

    m_HoverHint = m_PendingHint;
    m_HoverHintAnchor = m_PendingHintAnchor;
    m_PendingHint.clear();
    InvalidateRect(m_hWnd, nullptr, TRUE);
}

void CPJ64Plus::OnMouseLeave(void)
{
    m_TrackingMouseLeave = false;
    if (m_hWnd != nullptr)
    {
        KillTimer(m_hWnd, HINT_TIMER_ID);
    }
    bool WasShowing = !m_HoverHint.empty();
    m_HoverHint.clear();
    m_PendingHint.clear();
    if (WasShowing)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CPJ64Plus::OnMouseMove(int X, int Y)
{
    if (!m_TrackingMouseLeave)
    {
        TRACKMOUSEEVENT Track = {sizeof(Track), TME_LEAVE, m_hWnd, 0};
        if (TrackMouseEvent(&Track))
        {
            m_TrackingMouseLeave = true;
        }
    }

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
    UpdateTopBarRects(Client);
    UpdateHeaderRects(Client);
    SHELL_HIT Hit = HitTest(X, Y, Client);
    int Item = (Hit == Hit_Item || Hit == Hit_Favorite || Hit == Hit_PlayTime || Hit == Hit_File) ? (m_ViewMode == ShellView_Table ? RowAt(X, Y) : TileAt(X, Y)) : -1;
    int Section = Hit == Hit_Section ? SectionAt(X, Y) : -1;
    int Region = Hit == Hit_Region ? RegionAt(X, Y) : -1;
    int CoverStyle = Hit == Hit_CoverStyle ? CoverStyleAt(X, Y) : -1;
    UpdateHoverHint(Hit, X, Y);
    if (Hit != m_HoverHit || Item != m_HoverTile || Section != m_HoverSection || Region != m_HoverRegion ||
        CoverStyle != m_HoverCoverStyle)
    {
        m_HoverHit = Hit;
        m_HoverTile = Item;
        m_HoverSection = Section;
        m_HoverRegion = Region;
        m_HoverCoverStyle = CoverStyle;
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

void CPJ64Plus::OnMouseDown(int X, int Y, bool DoubleClick)
{
    SetFocus(m_hWnd);

    bool WasShowing = !m_HoverHint.empty();
    if (m_hWnd != nullptr)
    {
        KillTimer(m_hWnd, HINT_TIMER_ID);
    }
    m_HoverHint.clear();
    m_PendingHint.clear();
    if (WasShowing)
    {
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }

    RECT Client = {0, 0, m_ClientWidth, m_ClientHeight};
    UpdateTopBarRects(Client);
    UpdateHeaderRects(Client);
    SHELL_HIT Hit = HitTest(X, Y, Client);

    switch (Hit)
    {
    case Hit_Region:
    {
        int Region = RegionAt(X, Y);
        if (Region >= 0)
        {
            SetSearchFocus(false);
            SetRegionFilter(Region);
            ApplyFilters();
        }
        return;
    }
    case Hit_CoverStyle:
    {
        int Style = CoverStyleAt(X, Y);
        if (Style >= 0)
        {
            SetSearchFocus(false);
            SetCoverStyle(Style);
        }
        return;
    }
    case Hit_Header:
    {
        int Column = HeaderAt(X, Y);
        if (Column >= 0)
        {
            SetSearchFocus(false);
            SetSortColumn(Column);
        }
        return;
    }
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
    case Hit_ViewGridCompact:
        SetGridZoom(GridZoom_Compact);
        SetViewMode(ShellView_Grid);
        return;
    case Hit_ViewGridLarge:
        SetGridZoom(GridZoom_Large);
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
    case Hit_Section:
    {
        int Section = SectionAt(X, Y);
        if (Section >= 0)
        {
            SetSection(Section);
        }
        return;
    }
    case Hit_Favorite:
    {
        int Item = m_ViewMode == ShellView_Table ? RowAt(X, Y) : TileAt(X, Y);
        size_t Count = m_ViewMode == ShellView_Table ? m_Rows.size() : m_Tiles.size();
        if (Item >= 0 && Item < (int)Count)
        {
            int RomIndex = m_ViewMode == ShellView_Table ? m_Rows[Item].RomIndex : m_Tiles[Item].RomIndex;
            const CRomList::ROM_INFO * Info = m_RomBrowser.RomInfo(RomIndex);
            if (Info != nullptr)
            {
                SetSearchFocus(false);
                ToggleFavorite(Info);
            }
        }
        return;
    }
    case Hit_File:
    {
        // The file icon is an information target, not a launch target: a click
        // opens the same ROM information dialog as the context menu entry.
        int Item = m_ViewMode == ShellView_Table ? RowAt(X, Y) : TileAt(X, Y);
        size_t Count = m_ViewMode == ShellView_Table ? m_Rows.size() : m_Tiles.size();
        if (Item >= 0 && Item < (int)Count)
        {
            SetSearchFocus(false);
            SelectCursor(Item);
            ::SendMessage(m_Parent, WM_COMMAND, MAKEWPARAM(ID_POPUPMENU_ROMINFORMATION, 0), 0);
        }
        return;
    }
    case Hit_PlayTime:
    {
        int Item = m_ViewMode == ShellView_Table ? RowAt(X, Y) : TileAt(X, Y);
        size_t Count = m_ViewMode == ShellView_Table ? m_Rows.size() : m_Tiles.size();
        if (Item >= 0 && Item < (int)Count)
        {
            SetSearchFocus(false);
            SelectCursor(Item);
            int RomIndex = m_ViewMode == ShellView_Table ? m_Rows[Item].RomIndex : m_Tiles[Item].RomIndex;
            ShowPlayStats(RomIndex);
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

void CPJ64Plus::OnRightClick(int X, int Y)
{
    RECT Client = {0, 0, m_ClientWidth, m_ClientHeight};
    int Item = -1;
    SHELL_HIT Hit = HitTest(X, Y, Client);
    if (Hit == Hit_Item || Hit == Hit_PlayTime || Hit == Hit_File)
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
    PJ64PlusTheme::ThemePopupMenu(Menu);

    POINT Screen = {X, Y};
    ::ClientToScreen(m_hWnd, &Screen);
    ::TrackPopupMenu(Popup, TPM_RIGHTBUTTON | TPM_LEFTALIGN, Screen.x, Screen.y, 0, m_Parent, nullptr);
    ::DestroyMenu(Menu);
}

void CPJ64Plus::OnMouseUp(void)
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

void CPJ64Plus::OnMouseWheel(int Delta)
{
    int Step = Scaled(90, ShellScale());
    ScrollTo(m_ScrollY - (Delta / 120) * Step);
}

void CPJ64Plus::OnTimer(void)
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

    // A modal dialog (for example the controller plugin's configuration
    // sheet) disables the main window, but this child window keeps receiving
    // its polling timer. Do not let the ROM browser react to the controller
    // in the background, otherwise scanning A/Start for a mapping would also
    // launch the selected game. Keep the previous state in sync so a button
    // held while the dialog was open is not treated as a fresh press after it
    // closes.
    HWND RootWindow = ::GetAncestor(m_hWnd, GA_ROOT);
    if (RootWindow == nullptr || !::IsWindowEnabled(RootWindow))
    {
        m_PrevButtons = State.wButtons;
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

std::string CPJ64Plus::CoversRoot(void) const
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

std::string CPJ64Plus::CoversDirectory(void) const
{
    return CoversDirectory(m_CoverStyle);
}

std::string CPJ64Plus::CoversDirectory(int Style) const
{
    if (Style < 0 || Style >= CoverStyle_Count)
    {
        Style = CoverStyle_Title;
    }
    return CoversRoot() + CoverFolderNames[Style] + "\\";
}

void CPJ64Plus::BuildCoverIndex(void)
{
    m_CoverFiles.clear();
    m_CoverIndexBuilt = true;

    // Only the active set is indexed. A missing cover deliberately falls back
    // to the letter placeholder instead of mixing title art into the box grid.
    // The value keeps its subfolder so the path can be rebuilt without a lookup.
    std::string CoversDir = CoversDirectory();
    WIN32_FIND_DATAA FindData;
    memset(&FindData, 0, sizeof(FindData));
    HANDLE Find = FindFirstFileA((CoversDir + "*.png").c_str(), &FindData);
    if (Find == INVALID_HANDLE_VALUE)
    {
        return;
    }

    std::string Prefix = std::string(CoverFolderNames[m_CoverStyle]) + "\\";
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
        AddCoverIndexKeys(m_CoverFiles, Prefix + FileName, Stem);
    } while (FindNextFileA(Find, &FindData) != 0);

    FindClose(Find);
}

HBITMAP CPJ64Plus::LoadShellLogo(void)
{
    HINSTANCE Instance = GetModuleHandle(nullptr);
    HRSRC Resource = FindResource(Instance, MAKEINTRESOURCE(IDR_PJ64PLUS_LOGO), RT_RCDATA);
    if (Resource == nullptr)
    {
        return nullptr;
    }

    HGLOBAL Global = LoadResource(Instance, Resource);
    LPVOID Data = Global == nullptr ? nullptr : LockResource(Global);
    DWORD Size = SizeofResource(Instance, Resource);
    if (Data == nullptr || Size == 0)
    {
        return nullptr;
    }

    size_t Width = 0, Height = 0;
    std::vector<uint8_t> Rgba;
    if (CN64Image::ReadPNG((uint8_t *)Data, Size, &Width, &Height, Rgba) != N64IMG_OK ||
        Width == 0 || Height == 0 || Rgba.size() < Width * Height * 4)
    {
        return nullptr;
    }

    // Downscale with a box filter (exact average per destination pixel) instead
    // of letting GDI's HALFTONE StretchBlt do it: at the 4x reduction used for
    // the logo the GDI filter softens text noticeably.
    size_t TargetWidth = (size_t)Scaled(ShellLogoWidth, ShellScale());
    size_t TargetHeight = (size_t)Scaled(ShellLogoHeight, ShellScale());
    if (TargetWidth > 0 && TargetHeight > 0 && TargetWidth < Width && TargetHeight < Height)
    {
        std::vector<uint8_t> Reduced(TargetWidth * TargetHeight * 4);
        for (size_t y = 0; y < TargetHeight; y++)
        {
            size_t SourceY0 = y * Height / TargetHeight;
            size_t SourceY1 = (y + 1) * Height / TargetHeight;
            if (SourceY1 <= SourceY0)
            {
                SourceY1 = SourceY0 + 1;
            }
            for (size_t x = 0; x < TargetWidth; x++)
            {
                size_t SourceX0 = x * Width / TargetWidth;
                size_t SourceX1 = (x + 1) * Width / TargetWidth;
                if (SourceX1 <= SourceX0)
                {
                    SourceX1 = SourceX0 + 1;
                }

                uint32_t SumAlpha = 0, SumRed = 0, SumGreen = 0, SumBlue = 0, Count = 0;
                for (size_t SourceY = SourceY0; SourceY < SourceY1; SourceY++)
                {
                    const uint8_t * Row = &Rgba[(SourceY * Width + SourceX0) * 4];
                    for (size_t SourceX = SourceX0; SourceX < SourceX1; SourceX++, Row += 4)
                    {
                        const uint32_t Alpha = Row[3];
                        SumAlpha += Alpha;
                        SumRed += Row[0] * Alpha;
                        SumGreen += Row[1] * Alpha;
                        SumBlue += Row[2] * Alpha;
                        Count++;
                    }
                }

                uint8_t * Out = &Reduced[(y * TargetWidth + x) * 4];
                if (SumAlpha == 0)
                {
                    Out[0] = Out[1] = Out[2] = Out[3] = 0;
                    continue;
                }
                Out[0] = (uint8_t)(SumRed / SumAlpha);
                Out[1] = (uint8_t)(SumGreen / SumAlpha);
                Out[2] = (uint8_t)(SumBlue / SumAlpha);
                Out[3] = (uint8_t)(SumAlpha / Count);
            }
        }
        Rgba.swap(Reduced);
        Width = TargetWidth;
        Height = TargetHeight;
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
        return nullptr;
    }

    // The top bar is a solid Well colour, so composite the logo onto it once
    // instead of adding an AlphaBlend dependency.
    COLORREF Back = ShellColor_Well();
    const uint8_t BackR = (uint8_t)GetRValue(Back);
    const uint8_t BackG = (uint8_t)GetGValue(Back);
    const uint8_t BackB = (uint8_t)GetBValue(Back);

    uint8_t * Dst = (uint8_t *)Bits;
    for (size_t i = 0; i < Width * Height; i++)
    {
        const uint8_t * Src = &Rgba[i * 4];
        uint8_t Alpha = Src[3];
        if (Alpha < 24)
        {
            Alpha = 0;
        }
        Dst[i * 4 + 0] = (uint8_t)((Src[2] * Alpha + BackB * (255 - Alpha)) / 255);
        Dst[i * 4 + 1] = (uint8_t)((Src[1] * Alpha + BackG * (255 - Alpha)) / 255);
        Dst[i * 4 + 2] = (uint8_t)((Src[0] * Alpha + BackR * (255 - Alpha)) / 255);
        Dst[i * 4 + 3] = 255;
    }

    m_LogoWidth = (int)Width;
    m_LogoHeight = (int)Height;
    return Bitmap;
}

void CPJ64Plus::DrawShellLogo(HDC hdc, const RECT & rc)
{
    if (m_LogoBitmap == nullptr)
    {
        return;
    }

    HDC MemDC = CreateCompatibleDC(hdc);
    if (MemDC == nullptr)
    {
        return;
    }

    HGDIOBJ OldBitmap = SelectObject(MemDC, m_LogoBitmap);
    int OldMode = SetStretchBltMode(hdc, HALFTONE);
    SetBrushOrgEx(hdc, 0, 0, nullptr);
    StretchBlt(hdc, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, MemDC, 0, 0, m_LogoWidth, m_LogoHeight,
               SRCCOPY);
    SetStretchBltMode(hdc, OldMode);
    SelectObject(MemDC, OldBitmap);
    DeleteDC(MemDC);
}

std::string CPJ64Plus::CoverCacheFile(void) const
{
    return CoverCacheFile(m_CoverStyle);
}

std::string CPJ64Plus::CoverCacheFile(int Style) const
{
    if (Style < 0 || Style >= CoverStyle_Count)
    {
        Style = CoverStyle_Title;
    }
    std::string SettingsDir = g_Settings->LoadStringVal(SupportFile_SettingsDirectory);
    if (!SettingsDir.empty() && SettingsDir[SettingsDir.length() - 1] != '\\')
    {
        SettingsDir += '\\';
    }
    return SettingsDir + "Covers." + CoverCacheSuffixes[Style] + ".cache";
}

std::string CPJ64Plus::CoverKey(const CRomList::ROM_INFO * Info) const
{
    if (Info == nullptr)
    {
        return std::string();
    }

    std::string Base = Info->szFullFileName;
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

    // Cache per ROM file, not per CartID. ROM hacks commonly reuse the retail
    // CartID; sharing that cache would give every hack the retail game's cover.
    std::string Key = LowerAscii(Base);
    if (Key.empty())
    {
        Key = LowerAscii(Info->CartID);
    }
    return Key;
}

bool CPJ64Plus::ResolveCoverPaths(const CRomList::ROM_INFO * Info, std::string & Key,
                                  std::vector<std::string> & Paths)
{
    if (Info == nullptr)
    {
        return false;
    }
    if (Key.empty())
    {
        Key = CoverKey(Info);
    }
    if (Key.empty())
    {
        return false;
    }
    if (!m_CoverIndexBuilt)
    {
        BuildCoverIndex();
    }

    std::string Base = Info->szFullFileName;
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

    std::vector<std::string> Keys;
    AddCoverKey(Keys, Info->CartID);
    AddCoverKey(Keys, Base);
    const char * GoodName = Info->GoodName;
    if (GoodName[0] == 0 || strcmp(GoodName, "#340#") == 0)
    {
        GoodName = Info->FileName;
    }
    AddCoverKey(Keys, GoodName);
    if (Info->Name[0] != 0 && strcmp(Info->Name, "#321#") != 0)
    {
        AddCoverKey(Keys, Info->Name);
    }
    AddCoverKey(Keys, Info->InternalName);
    AddCoverKey(Keys, Info->FileName);

    std::string CoversRootDir = CoversRoot();
    for (size_t i = 0; i < Keys.size(); i++)
    {
        std::vector<std::string> Candidates;
        if (!Keys[i].empty())
        {
            Candidates.push_back(CoversRootDir + CoverFolderNames[m_CoverStyle] + "\\" + Keys[i] + ".png");
        }

        std::vector<std::string> CoverKeys = CoverNameKeys(Keys[i]);
        for (size_t k = 0; k < CoverKeys.size(); k++)
        {
            COVER_INDEX::iterator Found = m_CoverFiles.find(CoverKeys[k]);
            if (Found != m_CoverFiles.end())
            {
                Candidates.push_back(CoversRootDir + Found->second);
                break;
            }
            std::string Sorted = SortedCoverKey(CoverKeys[k]);
            Found = m_CoverFiles.find(Sorted);
            if (Found != m_CoverFiles.end())
            {
                Candidates.push_back(CoversRootDir + Found->second);
                break;
            }
        }

        for (size_t c = 0; c < Candidates.size(); c++)
        {
            bool Duplicate = false;
            for (size_t p = 0; p < Paths.size(); p++)
            {
                if (Paths[p] == Candidates[c])
                {
                    Duplicate = true;
                    break;
                }
            }
            if (!Duplicate)
            {
                Paths.push_back(Candidates[c]);
            }
        }
    }
    return !Paths.empty();
}

void CPJ64Plus::QueueCover(const std::string & Key, const std::vector<std::string> & Paths)
{
    if (Key.empty() || Paths.empty())
    {
        return;
    }

    EnterCriticalSection(&m_CoverLock);
    bool Queued = m_CoverRequests.find(Key) != m_CoverRequests.end();
    COVER_MAP::iterator Cached = m_Covers.find(Key);
    bool Done = Cached != m_Covers.end() && (Cached->second.Bitmap != nullptr || Cached->second.Failed);
    if (!Queued && !Done)
    {
        COVER_REQUEST Request;
        Request.Key = Key;
        Request.Paths = Paths;
        m_CoverRequests.insert(COVER_REQUEST_MAP::value_type(Key, Request));
    }
    LeaveCriticalSection(&m_CoverLock);

    if (!Queued && !Done && m_CoverWakeEvent != nullptr)
    {
        SetEvent(m_CoverWakeEvent);
    }
}

void CPJ64Plus::QueueAllCovers(void)
{
    if (!m_CoverIndexBuilt)
    {
        BuildCoverIndex();
    }

    size_t Count = m_RomBrowser.RomInfoCount();
    for (size_t i = 0; i < Count; i++)
    {
        const CRomList::ROM_INFO * Info = m_RomBrowser.RomInfo(i);
        std::string Key = CoverKey(Info);
        std::vector<std::string> Paths;
        if (ResolveCoverPaths(Info, Key, Paths))
        {
            QueueCover(Key, Paths);
        }
    }
}

void CPJ64Plus::StartCoverLoader(void)
{
    if (m_CoverLoaderStarted)
    {
        return;
    }

    m_CoverStop = false;
    if (m_CoverWakeEvent != nullptr)
    {
        ResetEvent(m_CoverWakeEvent);
    }

    // Loading the cache reads ~100 MB and creates hundreds of DIBs. Doing
    // that here blocked window creation; the worker does it instead.
    m_CoverThread = CreateThread(nullptr, 0, CoverThreadProc, this, 0, nullptr);
    if (m_CoverThread == nullptr)
    {
        return;
    }
    m_CoverLoaderStarted = true;
    QueueAllCovers();
}

void CPJ64Plus::StopCoverLoader(void)
{
    if (!m_CoverLoaderStarted)
    {
        return;
    }

    m_CoverStop = true;
    if (m_CoverWakeEvent != nullptr)
    {
        SetEvent(m_CoverWakeEvent);
    }
    if (m_CoverThread != nullptr)
    {
        WaitForSingleObject(m_CoverThread, INFINITE);
        CloseHandle(m_CoverThread);
        m_CoverThread = nullptr;
    }
    m_CoverLoaderStarted = false;
}

void CPJ64Plus::CoverDirectoryStamp(DWORD & Count, ULARGE_INTEGER & LatestWrite) const
{
    Count = 0;
    LatestWrite.QuadPart = 0;

    // Both folders are stamped, so adding or replacing art in either set
    // invalidates the cache even when it only changes the fallback images.
    for (int Style = 0; Style < CoverStyle_Count; Style++)
    {
        std::string CoversDir = CoversDirectory(Style);
        WIN32_FIND_DATAA FindData;
        memset(&FindData, 0, sizeof(FindData));
        HANDLE Find = FindFirstFileA((CoversDir + "*.png").c_str(), &FindData);
        if (Find == INVALID_HANDLE_VALUE)
        {
            continue;
        }

        do
        {
            if ((FindData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
            {
                continue;
            }
            Count++;
            ULARGE_INTEGER WriteTime;
            WriteTime.LowPart = FindData.ftLastWriteTime.dwLowDateTime;
            WriteTime.HighPart = FindData.ftLastWriteTime.dwHighDateTime;
            if (WriteTime.QuadPart > LatestWrite.QuadPart)
            {
                LatestWrite = WriteTime;
            }
        } while (FindNextFileA(Find, &FindData) != 0);
        FindClose(Find);
    }
}

void CPJ64Plus::LoadCoverCache(DWORD CoverCount, ULARGE_INTEGER LatestWrite)
{
    COVER_MAP Loaded;
    std::ifstream File(CoverCacheFile().c_str(), std::ios::binary | std::ios::ate);
    if (!File.good())
    {
        return;
    }
    std::streamsize Size = File.tellg();
    if (Size < 28)
    {
        return;
    }
    File.seekg(0, std::ios::beg);
    std::vector<uint8_t> Data((size_t)Size);
    File.read((char *)&Data[0], Size);
    if (!File.good())
    {
        return;
    }

    size_t Pos = 0;
    if (Data.size() < 8 || memcmp(&Data[0], CoverCacheMagic, sizeof(CoverCacheMagic)) != 0)
    {
        return;
    }
    Pos = 8;
    uint32_t Version = 0, Count = 0, DirectoryCount = 0, Low = 0, High = 0;
    if (!GetCacheU32(Data, Pos, Version) || !GetCacheU32(Data, Pos, Count) ||
        !GetCacheU32(Data, Pos, DirectoryCount) || !GetCacheU32(Data, Pos, Low) ||
        !GetCacheU32(Data, Pos, High))
    {
        return;
    }
    ULARGE_INTEGER StoredWrite;
    StoredWrite.LowPart = Low;
    StoredWrite.HighPart = High;
    if (Version != CoverCacheVersion || DirectoryCount != CoverCount ||
        StoredWrite.QuadPart != LatestWrite.QuadPart)
    {
        return;
    }

    for (uint32_t i = 0; i < Count; i++)
    {
        uint32_t KeyLength = 0, Width = 0, Height = 0, BytesLength = 0;
        if (!GetCacheU32(Data, Pos, KeyLength) || KeyLength == 0 || KeyLength > 512 ||
            Pos + KeyLength > Data.size())
        {
            return;
        }
        std::string Key((const char *)&Data[Pos], KeyLength);
        Pos += KeyLength;
        if (!GetCacheU32(Data, Pos, Width) || !GetCacheU32(Data, Pos, Height) ||
            !GetCacheU32(Data, Pos, BytesLength) || Width == 0 || Height == 0 ||
            Width > CoverThumbMaxWidth * 2 || Height > CoverThumbMaxHeight * 2)
        {
            return;
        }
        uint64_t Expected = (uint64_t)Width * Height * 4;
        if (BytesLength != Expected || Pos + BytesLength > Data.size())
        {
            return;
        }

        std::vector<uint8_t> Bytes(&Data[Pos], &Data[Pos] + BytesLength);
        Pos += BytesLength;
        HBITMAP Bitmap = CreateThumbBitmap(Bytes, (int)Width, (int)Height);
        if (Bitmap == nullptr)
        {
            continue;
        }
        COVER_ITEM Item;
        Item.Bitmap = Bitmap;
        Item.Width = (int)Width;
        Item.Height = (int)Height;
        Loaded[Key] = Item;
    }

    EnterCriticalSection(&m_CoverLock);
    for (COVER_MAP::iterator itr = Loaded.begin(); itr != Loaded.end(); itr++)
    {
        m_Covers[itr->first] = itr->second;
    }
    m_CoverCacheDirty = false;
    LeaveCriticalSection(&m_CoverLock);
}

void CPJ64Plus::SaveCoverCache(DWORD CoverCount, ULARGE_INTEGER LatestWrite)
{
    struct CACHE_ENTRY
    {
        std::string Key;
        HBITMAP Bitmap;
        std::vector<uint8_t> Bytes;
        uint32_t Width;
        uint32_t Height;
    };

    std::vector<CACHE_ENTRY> Entries;
    EnterCriticalSection(&m_CacheLock);
    EnterCriticalSection(&m_CoverLock);
    if (!m_CoverCacheDirty)
    {
        LeaveCriticalSection(&m_CoverLock);
        LeaveCriticalSection(&m_CacheLock);
        return;
    }
    for (COVER_MAP::iterator itr = m_Covers.begin(); itr != m_Covers.end(); itr++)
    {
        if (itr->second.Bitmap != nullptr && !itr->second.Failed)
        {
            CACHE_ENTRY Entry;
            Entry.Key = itr->first;
            Entry.Bitmap = itr->second.Bitmap;
            Entry.Width = (uint32_t)itr->second.Width;
            Entry.Height = (uint32_t)itr->second.Height;
            Entries.push_back(Entry);
        }
    }
    LeaveCriticalSection(&m_CoverLock);

    for (size_t i = 0; i < Entries.size();)
    {
        if (ReadBitmapBytes(Entries[i].Bitmap, (int)Entries[i].Width, (int)Entries[i].Height,
                            Entries[i].Bytes))
        {
            i++;
        }
        else
        {
            Entries.erase(Entries.begin() + i);
        }
    }
    if (Entries.empty())
    {
        EnterCriticalSection(&m_CoverLock);
        m_CoverCacheDirty = false;
        LeaveCriticalSection(&m_CoverLock);
        LeaveCriticalSection(&m_CacheLock);
        return;
    }

    std::vector<uint8_t> Data;
    Data.insert(Data.end(), CoverCacheMagic, CoverCacheMagic + sizeof(CoverCacheMagic));
    PutCacheU32(Data, CoverCacheVersion);
    PutCacheU32(Data, (uint32_t)Entries.size());
    PutCacheU32(Data, CoverCount);
    PutCacheU32(Data, LatestWrite.LowPart);
    PutCacheU32(Data, LatestWrite.HighPart);
    for (size_t i = 0; i < Entries.size(); i++)
    {
        const CACHE_ENTRY & Entry = Entries[i];
        PutCacheU32(Data, (uint32_t)Entry.Key.length());
        Data.insert(Data.end(), Entry.Key.begin(), Entry.Key.end());
        PutCacheU32(Data, Entry.Width);
        PutCacheU32(Data, Entry.Height);
        PutCacheU32(Data, (uint32_t)Entry.Bytes.size());
        Data.insert(Data.end(), Entry.Bytes.begin(), Entry.Bytes.end());
    }

    std::string FileName = CoverCacheFile();
    std::string TempFile = FileName + ".tmp";
    bool Saved = false;
    {
        std::ofstream File(TempFile.c_str(), std::ios::binary | std::ios::trunc);
        if (File.good())
        {
            File.write((const char *)&Data[0], Data.size());
            File.close();
            Saved = !File.fail();
        }
    }
    if (Saved)
    {
        DeleteFileA(FileName.c_str());
        Saved = MoveFileA(TempFile.c_str(), FileName.c_str()) != FALSE;
    }
    if (!Saved)
    {
        DeleteFileA(TempFile.c_str());
    }

    EnterCriticalSection(&m_CoverLock);
    if (Saved)
    {
        m_CoverCacheDirty = false;
    }
    LeaveCriticalSection(&m_CoverLock);
    LeaveCriticalSection(&m_CacheLock);
}

void CPJ64Plus::NotifyCoverReady(void)
{
    EnterCriticalSection(&m_CoverLock);
    if (m_RebuildActive && m_CoverRequests.empty() && m_RebuildDone >= m_RebuildQueued)
    {
        m_RebuildActive = false;
        m_RebuildFinished = true;
        m_RebuildFinishedTick = GetTickCount();
        if (m_hWnd != nullptr)
        {
            SetTimer(m_hWnd, REBUILD_TIMER_ID, 250, nullptr);
        }
    }
    LeaveCriticalSection(&m_CoverLock);

    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}

void CPJ64Plus::OnRebuildTimer(void)
{
    if (!m_RebuildFinished)
    {
        KillTimer(m_hWnd, REBUILD_TIMER_ID);
        return;
    }
    if (GetTickCount() - m_RebuildFinishedTick < REBUILD_SUMMARY_MS)
    {
        return;
    }

    KillTimer(m_hWnd, REBUILD_TIMER_ID);
    m_RebuildFinished = false;
    if (m_hWnd != nullptr)
    {
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}

DWORD WINAPI CPJ64Plus::CoverThreadProc(LPVOID Parameter)
{
    CPJ64Plus * Shell = (CPJ64Plus *)Parameter;

    // Do the blocking disk work off the UI thread so the window appears
    // immediately. Cached covers become visible after this one notification.
    DWORD CoverCount = 0;
    ULARGE_INTEGER LatestWrite;
    Shell->CoverDirectoryStamp(CoverCount, LatestWrite);
    EnterCriticalSection(&Shell->m_CacheLock);
    Shell->LoadCoverCache(CoverCount, LatestWrite);
    LeaveCriticalSection(&Shell->m_CacheLock);
    if (Shell->m_hWnd != nullptr)
    {
        PostMessage(Shell->m_hWnd, WM_COVER_READY, 0, 0);
    }

    for (;;)
    {
        std::string Key;
        std::vector<std::string> Paths;

        EnterCriticalSection(&Shell->m_CoverLock);
        if (Shell->m_CoverStop)
        {
            LeaveCriticalSection(&Shell->m_CoverLock);
            break;
        }
        if (Shell->m_CoverRequests.empty())
        {
            bool Dirty = Shell->m_CoverCacheDirty;
            LeaveCriticalSection(&Shell->m_CoverLock);
            if (Dirty)
            {
                DWORD StampCount = 0;
                ULARGE_INTEGER StampWrite;
                Shell->CoverDirectoryStamp(StampCount, StampWrite);
                Shell->SaveCoverCache(StampCount, StampWrite);
            }
            WaitForSingleObject(Shell->m_CoverWakeEvent, INFINITE);
            continue;
        }

        COVER_REQUEST Request = Shell->m_CoverRequests.begin()->second;
        Shell->m_CoverRequests.erase(Shell->m_CoverRequests.begin());
        LONG Generation = Shell->m_CoverGeneration;
        LeaveCriticalSection(&Shell->m_CoverLock);
        Key = Request.Key;
        Paths = Request.Paths;

        EnterCriticalSection(&Shell->m_CoverLock);
        COVER_MAP::iterator Existing = Shell->m_Covers.find(Key);
        bool AlreadyDone = Existing != Shell->m_Covers.end() &&
                           (Existing->second.Bitmap != nullptr || Existing->second.Failed);
        LeaveCriticalSection(&Shell->m_CoverLock);
        if (AlreadyDone)
        {
            continue;
        }

        std::vector<uint8_t> Png;
        for (size_t i = 0; i < Paths.size(); i++)
        {
            std::ifstream File(Paths[i].c_str(), std::ios::binary | std::ios::ate);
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
            Png.resize((size_t)Size);
            File.read((char *)&Png[0], Size);
            if (File.good())
            {
                break;
            }
            Png.clear();
        }

        std::vector<uint8_t> Bytes;
        int Width = 0, Height = 0;
        bool Decoded = !Png.empty() && MakeCoverThumb(Png, Bytes, Width, Height);
        HBITMAP Bitmap = Decoded ? CreateThumbBitmap(Bytes, Width, Height) : nullptr;
        if (Bitmap == nullptr)
        {
            Bytes.clear();
            Width = 0;
            Height = 0;
        }

        EnterCriticalSection(&Shell->m_CoverLock);
        if (Shell->m_CoverStop)
        {
            LeaveCriticalSection(&Shell->m_CoverLock);
            if (Bitmap != nullptr)
            {
                DeleteObject(Bitmap);
            }
            break;
        }
        if (Generation != Shell->m_CoverGeneration)
        {
            // The cover style changed while this file was being decoded; the
            // bitmap belongs to the previous set, so drop it instead of mixing
            // title art into the box grid.
            LeaveCriticalSection(&Shell->m_CoverLock);
            if (Bitmap != nullptr)
            {
                DeleteObject(Bitmap);
            }
            continue;
        }
        COVER_ITEM & Item = Shell->m_Covers[Key];
        Item.Bitmap = Bitmap;
        Item.Width = Width;
        Item.Height = Height;
        Item.Failed = Bitmap == nullptr;
        if (Bitmap != nullptr)
        {
            Shell->m_CoverCacheDirty = true;
        }
        if (Shell->m_RebuildActive)
        {
            Shell->m_RebuildDone++;
            if (Bitmap != nullptr)
            {
                Shell->m_RebuildFound++;
            }
        }
        LeaveCriticalSection(&Shell->m_CoverLock);

        if (Shell->m_hWnd != nullptr)
        {
            PostMessage(Shell->m_hWnd, WM_COVER_READY, 0, 0);
        }
    }
    return 0;
}

HBITMAP CPJ64Plus::LoadCover(const CRomList::ROM_INFO * Info)
{
    std::string Key = CoverKey(Info);
    if (Key.empty())
    {
        return nullptr;
    }
    if (!m_CoverIndexBuilt)
    {
        BuildCoverIndex();
    }

    EnterCriticalSection(&m_CoverLock);
    COVER_MAP::iterator Cached = m_Covers.find(Key);
    HBITMAP Bitmap = Cached != m_Covers.end() ? Cached->second.Bitmap : nullptr;
    bool Failed = Cached != m_Covers.end() && Cached->second.Failed;
    LeaveCriticalSection(&m_CoverLock);
    if (Bitmap != nullptr || Failed)
    {
        return Bitmap;
    }

    std::vector<std::string> Paths;
    if (ResolveCoverPaths(Info, Key, Paths))
    {
        QueueCover(Key, Paths);
    }
    return nullptr;
}

void CPJ64Plus::ReleaseCovers(void)
{
    EnterCriticalSection(&m_CoverLock);
    for (COVER_MAP::iterator itr = m_Covers.begin(); itr != m_Covers.end(); itr++)
    {
        if (itr->second.Bitmap != nullptr)
        {
            DeleteObject(itr->second.Bitmap);
        }
    }
    m_Covers.clear();
    m_CoverRequests.clear();
    LeaveCriticalSection(&m_CoverLock);
}

LRESULT CALLBACK CPJ64Plus::WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CPJ64Plus * Shell = (CPJ64Plus *)GetWindowLongPtr(hWnd, GWLP_USERDATA);

    switch (uMsg)
    {
    case WM_CREATE:
    {
        LPCREATESTRUCT CreateStruct = (LPCREATESTRUCT)lParam;
        Shell = (CPJ64Plus *)CreateStruct->lpCreateParams;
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
    case WM_COVER_READY:
        if (Shell != nullptr)
        {
            Shell->NotifyCoverReady();
        }
        return 0;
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
    case WM_SETCURSOR:
        if (Shell != nullptr && LOWORD(lParam) == HTCLIENT)
        {
            // The file icon opens the ROM information dialog, the favourite
            // star toggles itself and the play time opens the statistics
            // dialog, so show a hand cursor on all click targets.
            POINT Point = {0, 0};
            RECT Client;
            ::GetClientRect(hWnd, &Client);
            if (::GetCursorPos(&Point) && ::ScreenToClient(hWnd, &Point))
            {
                SHELL_HIT Hit = Shell->HitTest(Point.x, Point.y, Client);
                if (Hit == Hit_File || Hit == Hit_Favorite || Hit == Hit_PlayTime)
                {
                    ::SetCursor(::LoadCursor(nullptr, IDC_HAND));
                    return TRUE;
                }
            }
        }
        break;
    case WM_MOUSEMOVE:
        if (Shell != nullptr)
        {
            Shell->OnMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        }
        return 0;
    case WM_MOUSELEAVE:
        if (Shell != nullptr)
        {
            Shell->OnMouseLeave();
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
        else if (Shell != nullptr && wParam == HINT_TIMER_ID)
        {
            Shell->OnHintTimer();
        }
        else if (Shell != nullptr && wParam == REBUILD_TIMER_ID)
        {
            Shell->OnRebuildTimer();
        }
        return 0;
    case WM_DESTROY:
        if (Shell != nullptr)
        {
            Shell->ReleaseCovers();
        }
        KillTimer(hWnd, HINT_TIMER_ID);
        KillTimer(hWnd, REBUILD_TIMER_ID);
        SetWindowLongPtr(hWnd, GWLP_USERDATA, 0);
        return 0;
    default:
        break;
    }

    return DefWindowProc(hWnd, uMsg, wParam, lParam);
}
