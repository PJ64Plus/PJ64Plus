#include "stdafx.h"

#include <Project64/Settings/UISettings.h>

#include <shlobj.h>

#include "MainWindow.h"

CRomBrowser::CRomBrowser(HWND & MainWindow) :
    m_WatchThreadID(0),
    m_WatchThread(nullptr),
    m_WatchStopEvent(nullptr),
    m_MainWindow(MainWindow)
{
}

CRomBrowser::~CRomBrowser(void)
{
    WatchThreadStop();
}

void CRomBrowser::RomListReset(void)
{
    // Restart the directory watcher when the ROM folder changed.
    if (m_WatchRomDir != stdstr(g_Settings->LoadStringVal(RomList_GameDir)).ToUTF16())
    {
        WatchThreadStop();
        WatchThreadStart();
    }
}

void CRomBrowser::RomListLoaded(void)
{
    // The ROM list is loaded on a worker thread as well; let the UI thread
    // rebuild the shell tiles once the data is complete.
    if (IsWindow(m_MainWindow))
    {
        PostMessage(m_MainWindow, WM_SHELL_REFRESH, 0, 0);
    }
}

void CRomBrowser::LaunchRom(size_t Index)
{
    if (Index >= m_RomInfo.size())
    {
        return;
    }
    ROM_INFO * pRomInfo = &m_RomInfo[Index];
    if (pRomInfo == nullptr)
    {
        return;
    }
    m_StopRefresh = true;

    if ((CPath(pRomInfo->szFullFileName).GetExtension() != "ndd") && (CPath(pRomInfo->szFullFileName).GetExtension() != "d64"))
    {
        CN64System::RunFileImage(pRomInfo->szFullFileName);
    }
    else
    {
        CN64System::RunDiskImage(pRomInfo->szFullFileName);
    }
}

int32_t CALLBACK CRomBrowser::SelectRomDirCallBack(HWND hwnd, uint32_t uMsg, uint32_t /*lp*/, uint32_t lpData)
{
    switch (uMsg)
    {
    case BFFM_INITIALIZED:
        if (lpData)
        {
            SendMessage(hwnd, BFFM_SETSELECTION, TRUE, lpData);
            SetWindowText(hwnd, wGS(DIR_SELECT_ROM).c_str());
        }
        break;
    }
    return 0;
}

void CRomBrowser::SelectRomDir(void)
{
    wchar_t SelectedDir[MAX_PATH];
    BROWSEINFO bi;

    std::wstring title = wGS(SELECT_ROM_DIR);

    stdstr RomDir = g_Settings->LoadStringVal(RomList_GameDir).c_str();
    bi.hwndOwner = m_MainWindow;
    bi.pidlRoot = nullptr;
    bi.pszDisplayName = SelectedDir;
    bi.lpszTitle = title.c_str();
    bi.ulFlags = BIF_RETURNFSANCESTORS | BIF_RETURNONLYFSDIRS | BIF_USENEWUI;
    bi.lpfn = (BFFCALLBACK)SelectRomDirCallBack;
    bi.lParam = (UINT_PTR)RomDir.c_str();
    LPITEMIDLIST pidl = SHBrowseForFolder(&bi);
    if (pidl != nullptr)
    {
        wchar_t Directory[_MAX_PATH];
        if (SHGetPathFromIDList(pidl, Directory))
        {
            CPath NewRomDir(stdstr().FromUTF16(Directory), "");
            g_Settings->SaveString(RomList_GameDir, NewRomDir.GetDriveDirectory());
            Notify().AddRecentDir(NewRomDir.GetDriveDirectory().c_str());
            RefreshRomList();
        }
    }
}

bool CRomBrowser::RomDirNeedsRefresh(void)
{
    bool InWatchThread = (m_WatchThreadID == GetCurrentThreadId());

    CPath FileName = CPath(g_Settings->LoadStringVal(RomList_RomListCache));
    FileName.NormalizePath(CPath::MODULE_DIRECTORY);
    if (!FileName.Exists())
    {
        return true;
    }

    CFile hFile(FileName, CFileBase::modeRead);
    if (!hFile.IsOpen())
    {
        return false;
    }

    unsigned char CurrentFileMD5[16];
    hFile.Read(&CurrentFileMD5, sizeof(CurrentFileMD5));
    hFile.Close();

    strlist FileNames;
    if (!GetRomFileNames(FileNames, CPath(g_Settings->LoadStringVal(RomList_GameDir)), stdstr(""), InWatchThread))
    {
        return false;
    }
    FileNames.sort();

    MD5 NewMd5 = RomListHash(FileNames);
    return memcmp(NewMd5.raw_digest(), CurrentFileMD5, sizeof(CurrentFileMD5)) != 0;
}

void CRomBrowser::WatchRomDirChanged(CRomBrowser * _this)
{
    try
    {
        _this->m_WatchRomDir = stdstr(g_Settings->LoadStringVal(RomList_GameDir)).ToUTF16();
        if (_this->RomDirNeedsRefresh())
        {
            PostMessage(_this->m_MainWindow, WM_COMMAND, ID_FILE_REFRESHROMLIST, 0);
        }
        HANDLE hChange[] = {
            _this->m_WatchStopEvent,
            FindFirstChangeNotification(_this->m_WatchRomDir.c_str(), g_Settings->LoadBool(RomList_GameDirRecursive), FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_SIZE),
        };
        for (;;)
        {
            if (WaitForMultipleObjects(sizeof(hChange) / sizeof(hChange[0]), hChange, false, INFINITE) == WAIT_OBJECT_0)
            {
                FindCloseChangeNotification(hChange[1]);
                return;
            }
            if (_this->RomDirNeedsRefresh())
            {
                PostMessage(_this->m_MainWindow, WM_COMMAND, ID_FILE_REFRESHROMLIST, 0);
            }
            if (!FindNextChangeNotification(hChange[1]))
            {
                FindCloseChangeNotification(hChange[1]);
                return;
            }
        }
    }
    catch (...)
    {
        WriteTrace(TraceUserInterface, TraceError, __FUNCTION__ ":  Unhandled Exception");
    }
}

void CRomBrowser::WatchThreadStart(void)
{
    if (m_WatchThread != nullptr)
    {
        return;
    }
    WatchThreadStop();
    if (m_WatchStopEvent == nullptr)
    {
        m_WatchStopEvent = CreateEvent(nullptr, true, false, nullptr);
    }
    m_WatchThread = CreateThread(nullptr, 0, (LPTHREAD_START_ROUTINE)WatchRomDirChanged, this, 0, &m_WatchThreadID);
}

void CRomBrowser::WatchThreadStop(void)
{
    if (m_WatchThread == nullptr)
    {
        return;
    }
    SetEvent(m_WatchStopEvent);
    DWORD ExitCode = 0;
    for (int32_t count = 0; count < 20; count++)
    {
        GetExitCodeThread(m_WatchThread, &ExitCode);
        if (ExitCode != STILL_ACTIVE)
        {
            break;
        }
        Sleep(200);
    }
    if (ExitCode == STILL_ACTIVE)
    {
        TerminateThread(m_WatchThread, 0);
    }

    CloseHandle(m_WatchThread);
    CloseHandle(m_WatchStopEvent);
    m_WatchStopEvent = nullptr;
    m_WatchThread = nullptr;
    m_WatchThreadID = 0;
}

bool CRomBrowser::GetRomFileNames(strlist & FileList, const CPath & BaseDirectory, const std::string & Directory, bool InWatchThread)
{
    if (!BaseDirectory.DirectoryExists())
    {
        return false;
    }
    CPath SearchPath(BaseDirectory, "*.*");
    SearchPath.AppendDirectory(Directory.c_str());

    if (!SearchPath.FindFirst(CPath::FIND_ATTRIBUTE_ALLFILES))
    {
        return false;
    }

    do
    {
        if (InWatchThread && WaitForSingleObject(m_WatchStopEvent, 0) != WAIT_TIMEOUT)
        {
            return false;
        }

        if (SearchPath.IsDirectory())
        {
            if (g_Settings->LoadBool(RomList_GameDirRecursive))
            {
                CPath CurrentDir(Directory);
                CurrentDir.AppendDirectory(SearchPath.GetLastDirectory().c_str());
                GetRomFileNames(FileList, BaseDirectory, CurrentDir, InWatchThread);
            }
        }
        else
        {
            AddFileNameToList(FileList, Directory, SearchPath);
        }
    } while (SearchPath.FindNext());
    return true;
}
