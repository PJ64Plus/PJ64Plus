#pragma once

#include <Project64-core/RomList/RomList.h>

class CMainGui;

/*
 * The ROM browser is now the data provider for the Xbox shell only.
 * The old SysListView32 based browser has been removed completely.
 */
class CRomBrowser :
    public CRomList
{
public:
    CRomBrowser(HWND & hMainWindow);
    ~CRomBrowser(void);

    size_t RomInfoCount(void) const
    {
        return m_RomInfo.size();
    }
    const CRomList::ROM_INFO * RomInfo(size_t Index) const
    {
        return Index < m_RomInfo.size() ? &m_RomInfo[Index] : nullptr;
    }
    void LaunchRom(size_t Index);
    void SelectRomDir(void);

protected:
    void RomListReset(void);
    void RomListLoaded(void);

private:
    bool RomDirNeedsRefresh(void);
    bool GetRomFileNames(strlist & FileList, const CPath & BaseDirectory, const std::string & Directory, bool InWatchThread);
    void WatchThreadStart(void);
    void WatchThreadStop(void);

    static void WatchRomDirChanged(CRomBrowser * _this);
    static int CALLBACK SelectRomDirCallBack(HWND hwnd, uint32_t uMsg, uint32_t lp, uint32_t lpData);

    HANDLE m_WatchThread, m_WatchStopEvent;
    DWORD m_WatchThreadID;
    HWND & m_MainWindow;
    std::wstring m_WatchRomDir;
};
