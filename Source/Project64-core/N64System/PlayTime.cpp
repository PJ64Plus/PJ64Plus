#include "stdafx.h"
#include "PlayTime.h"

#include <Common/IniFile.h>
#include <Common/path.h>

#include <cstdio>
#include <cstdlib>

#ifdef _WIN32
#include <windows.h>
#endif

CPlayTime * g_PlayTime = nullptr;

namespace
{
// A frame is normally ~16 ms apart. Anything much larger means the emulation
// thread was stalled (loading, debugger, suspend), so cap the sample instead of
// adding the whole gap to the game's play time.
const uint64_t MaxSampleUs = 1000000;

// Persist the running session often enough that a crash only loses a few
// seconds of play time. The checkpoint is a tiny file and is written without a
// disk flush, so it is cheap enough to do from the emulation thread.
const uint64_t CheckpointIntervalUs = 15000000;

const char * PlayTimeSection = "PlayTime";
const char * SessionSection = "Session";
}

CPlayTime::CPlayTime(void) :
    m_AccumUs(0),
    m_SinceCheckpointUs(0),
    m_CheckpointSeconds(0),
    m_SessionActive(false),
    m_Paused(false),
    m_Dirty(false),
    m_CheckpointRecovered(false)
{
}

CPlayTime::~CPlayTime(void)
{
    EndSession();
}

void CPlayTime::Initialize(void)
{
    CGuard Guard(m_CS);
    m_FileName.clear();
    m_CheckpointFile.clear();
    m_Times.clear();
    m_Dirty = false;
    m_CheckpointRecovered = false;
    m_SinceCheckpointUs = 0;
    m_CheckpointSeconds = 0;

    CPath Base(g_Settings->LoadStringVal(Cmd_BaseDirectory).c_str(), "");
    Base.AppendDirectory("Config");
    Base.SetNameExtension("PlayTime.ini");
    m_FileName = (const char *)Base;

    CPath Checkpoint(g_Settings->LoadStringVal(Cmd_BaseDirectory).c_str(), "");
    Checkpoint.AppendDirectory("Config");
    Checkpoint.SetNameExtension("PlayTime.session");
    m_CheckpointFile = (const char *)Checkpoint;

    Load();
    RecoverCheckpointLocked();
}

void CPlayTime::CleanUp(void)
{
    EndSession();

    CGuard Guard(m_CS);
    m_Times.clear();
    m_FileName.clear();
    m_CheckpointFile.clear();
}

void CPlayTime::StartSession(const char * Ident)
{
    CGuard Guard(m_CS);
    bool HadSession = m_SessionActive;
    FinishSession();
    if ((HadSession || m_Dirty) && SaveIfDirtyLocked())
    {
        DeleteCheckpointLocked();
    }

    m_SessionIdent = Ident != nullptr ? Ident : "";
    m_AccumUs = 0;
    m_SinceCheckpointUs = 0;
    m_SessionActive = !m_SessionIdent.empty();
    m_Paused = false;
    m_Last.SetToNow();
}

void CPlayTime::Tick(void)
{
    CGuard Guard(m_CS);
    TickLocked();
}

void CPlayTime::PauseSession(void)
{
    CGuard Guard(m_CS);
    if (!m_Paused)
    {
        TickLocked();
        WriteCheckpointLocked();
    }
    m_Paused = true;
}

void CPlayTime::ResumeSession(void)
{
    CGuard Guard(m_CS);
    if (!m_SessionActive)
    {
        return;
    }
    m_Paused = false;
    m_Last.SetToNow();
    m_SinceCheckpointUs = 0;
}

void CPlayTime::EndSession(void)
{
    CGuard Guard(m_CS);
    bool HadSession = m_SessionActive;
    FinishSession();
    if ((HadSession || m_Dirty) && SaveIfDirtyLocked())
    {
        DeleteCheckpointLocked();
    }
}

void CPlayTime::TickLocked(void)
{
    if (!m_SessionActive || m_Paused)
    {
        return;
    }

    HighResTimeStamp Now;
    Now.SetToNow();
    uint64_t NowUs = Now.GetMicroSeconds();
    uint64_t LastUs = m_Last.GetMicroSeconds();
    if (NowUs > LastUs)
    {
        uint64_t DeltaUs = NowUs - LastUs;
        if (DeltaUs > MaxSampleUs)
        {
            DeltaUs = MaxSampleUs;
        }
        m_AccumUs += DeltaUs;
        m_SinceCheckpointUs += DeltaUs;
    }
    m_Last = Now;

    if (m_SinceCheckpointUs >= CheckpointIntervalUs)
    {
        WriteCheckpointLocked();
    }
}

void CPlayTime::FinishSession(void)
{
    if (!m_SessionActive)
    {
        return;
    }

    TickLocked();

    if (!m_SessionIdent.empty() && m_AccumUs > 0)
    {
        // Round to the nearest second, but never lose a session that was
        // shorter than half a second.
        uint64_t Seconds = (m_AccumUs + 500000) / 1000000;
        if (Seconds == 0)
        {
            Seconds = 1;
        }
        m_Times[m_SessionIdent] += Seconds;
        m_Dirty = true;
    }

    m_SessionIdent.clear();
    m_AccumUs = 0;
    m_SinceCheckpointUs = 0;
    m_SessionActive = false;
    m_Paused = false;
}

bool CPlayTime::SaveIfDirtyLocked(void)
{
    if (!m_Dirty)
    {
        return true;
    }
    if (!Save())
    {
        return false;
    }
    m_Dirty = false;
    return true;
}

void CPlayTime::WriteCheckpointLocked(void)
{
    m_SinceCheckpointUs = 0;
    if (!m_SessionActive || m_SessionIdent.empty() || m_CheckpointFile.empty() || m_AccumUs == 0)
    {
        return;
    }

    if (!m_CheckpointRecovered)
    {
        RecoverCheckpointLocked();
        if (!m_CheckpointRecovered)
        {
            return;
        }
    }

    if (m_Dirty)
    {
        // A previous save failed. Do not replace the old checkpoint before
        // the totals it contains have made it into PlayTime.ini.
        if (!SaveIfDirtyLocked())
        {
            return;
        }
        DeleteCheckpointLocked();
    }

    // Round to the nearest second, but never store a session that was shorter
    // than half a second as zero.
    uint64_t SessionSeconds = (m_AccumUs + 500000) / 1000000;
    if (SessionSeconds == 0)
    {
        SessionSeconds = 1;
    }

    uint64_t TotalSeconds = SessionSeconds;
    std::map<std::string, uint64_t>::const_iterator Found = m_Times.find(m_SessionIdent);
    if (Found != m_Times.end())
    {
        TotalSeconds += Found->second;
    }

    if (TotalSeconds == m_CheckpointSeconds)
    {
        return;
    }

    std::string TempName = m_CheckpointFile + ".tmp";
    CPath(TempName.c_str()).Delete(true);

    FILE * File = fopen(TempName.c_str(), "wb");
    if (File == nullptr)
    {
        return;
    }

    bool Ok = fprintf(File, "[%s]\r\nIdent=%s\r\nSeconds=%llu\r\n",
                      SessionSection, m_SessionIdent.c_str(),
                      (unsigned long long)TotalSeconds) >= 0;
    if (fflush(File) != 0)
    {
        Ok = false;
    }
    if (fclose(File) != 0)
    {
        Ok = false;
    }

    if (!Ok)
    {
        CPath(TempName.c_str()).Delete(true);
        return;
    }

#ifdef _WIN32
    // A process crash leaves the OS file cache intact, so no write-through is
    // needed here. Keep the write cheap to avoid hitching the emulation thread.
    bool Moved = MoveFileExA(TempName.c_str(), m_CheckpointFile.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
    if (!Moved)
    {
        CPath(m_CheckpointFile.c_str()).Delete(true);
        Moved = MoveFileA(TempName.c_str(), m_CheckpointFile.c_str()) != 0;
        if (!Moved)
        {
            CPath(TempName.c_str()).Delete(true);
        }
    }
#else
    bool Moved = std::rename(TempName.c_str(), m_CheckpointFile.c_str()) == 0;
    if (!Moved)
    {
        CPath(TempName.c_str()).Delete(true);
    }
#endif

    if (Moved)
    {
        m_CheckpointSeconds = TotalSeconds;
    }
}

void CPlayTime::RecoverCheckpointLocked(void)
{
    if (m_CheckpointFile.empty())
    {
        m_CheckpointRecovered = true;
        return;
    }

    CPath Checkpoint(m_CheckpointFile.c_str());
    if (!Checkpoint.Exists())
    {
        m_CheckpointRecovered = true;
        return;
    }

    FILE * File = fopen(m_CheckpointFile.c_str(), "rb");
    if (File == nullptr)
    {
        return;
    }

    std::string Ident;
    uint64_t Seconds = 0;
    bool HasSeconds = false;
    char Buffer[512];
    while (fgets(Buffer, sizeof(Buffer), File) != nullptr)
    {
        std::string Line(Buffer);
        while (!Line.empty() &&
               (Line[Line.length() - 1] == '\r' || Line[Line.length() - 1] == '\n' ||
                Line[Line.length() - 1] == ' ' || Line[Line.length() - 1] == '\t'))
        {
            Line.erase(Line.length() - 1);
        }

        if (Line.find("Ident=") == 0)
        {
            Ident = Line.substr(6);
        }
        else if (Line.find("Seconds=") == 0)
        {
            const char * Value = Line.c_str() + 8;
            char * End = nullptr;
            unsigned long long Parsed = strtoull(Value, &End, 10);
            if (End != Value && End != nullptr && *End == 0)
            {
                Seconds = (uint64_t)Parsed;
                HasSeconds = true;
            }
        }
    }
    bool ReadError = ferror(File) != 0;
    fclose(File);
    if (ReadError)
    {
        return;
    }
    m_CheckpointRecovered = true;

    if (Ident.empty() || !HasSeconds || Seconds == 0)
    {
        DeleteCheckpointLocked();
        return;
    }

    std::map<std::string, uint64_t>::iterator Found = m_Times.find(Ident);
    if (Found == m_Times.end() || Found->second < Seconds)
    {
        m_Times[Ident] = Seconds;
        m_Dirty = true;
        if (!SaveIfDirtyLocked())
        {
            return;
        }
    }
    DeleteCheckpointLocked();
}

void CPlayTime::DeleteCheckpointLocked(void)
{
    m_CheckpointSeconds = 0;
    if (m_CheckpointFile.empty())
    {
        return;
    }
    CPath(m_CheckpointFile.c_str()).Delete(true);
    CPath((m_CheckpointFile + ".tmp").c_str()).Delete(true);
}

uint64_t CPlayTime::GetSeconds(const char * Ident) const
{
    if (Ident == nullptr || Ident[0] == 0)
    {
        return 0;
    }

    CGuard Guard(m_CS);
    std::map<std::string, uint64_t>::const_iterator Found = m_Times.find(Ident);
    return Found == m_Times.end() ? 0 : Found->second;
}

std::string CPlayTime::Ident(uint32_t Crc1, uint32_t Crc2, uint8_t Country)
{
    return stdstr_f("%08X-%08X-C:%X", Crc1, Crc2, Country);
}

namespace
{
std::string FormatPlayTime(uint64_t Seconds, bool WithSeconds)
{
    if (Seconds == 0)
    {
        return std::string();
    }

    uint64_t Hours = Seconds / 3600;
    uint64_t Minutes = (Seconds % 3600) / 60;
    uint64_t RemainingSeconds = Seconds % 60;
    if (Hours > 0)
    {
        if (WithSeconds)
        {
            return stdstr_f("%lluh %02llum %02llus", Hours, Minutes, RemainingSeconds);
        }
        return stdstr_f("%lluh %02llum", Hours, Minutes);
    }
    if (Minutes > 0)
    {
        if (WithSeconds)
        {
            return stdstr_f("%llum %02llus", Minutes, RemainingSeconds);
        }
        return stdstr_f("%llum", Minutes);
    }
    if (WithSeconds)
    {
        return stdstr_f("%llus", RemainingSeconds);
    }
    return "<1m";
}
}

std::string CPlayTime::Format(uint64_t Seconds)
{
    return FormatPlayTime(Seconds, false);
}

std::string CPlayTime::FormatWithSeconds(uint64_t Seconds)
{
    return FormatPlayTime(Seconds, true);
}

void CPlayTime::Load(void)
{
    // Do not create the file just to read it; the first finished session will.
    CIniFile Ini(m_FileName.c_str(), false, false);
    CIniFile::KeyValueData Values;
    Ini.GetKeyValueData(PlayTimeSection, Values);

    for (CIniFile::KeyValueData::const_iterator itr = Values.begin(); itr != Values.end(); ++itr)
    {
        if (itr->first.empty())
        {
            continue;
        }
        uint64_t Seconds = strtoull(itr->second.c_str(), nullptr, 10);
        if (Seconds > 0)
        {
            m_Times[itr->first] = Seconds;
        }
    }
}

bool CPlayTime::Save(void)
{
    if (m_FileName.empty())
    {
        return false;
    }

    std::string TempName = m_FileName + ".tmp";
    CPath(TempName.c_str()).Delete(true);

    {
        CIniFile Ini(TempName.c_str());
        if (!Ini.IsFileOpen())
        {
            CPath(TempName.c_str()).Delete(true);
            return false;
        }
        Ini.SetAutoFlush(false);
        Ini.DeleteSection(PlayTimeSection);
        for (std::map<std::string, uint64_t>::const_iterator itr = m_Times.begin(); itr != m_Times.end(); ++itr)
        {
            Ini.SaveString(PlayTimeSection, itr->first.c_str(),
                           stdstr_f("%llu", (unsigned long long)itr->second).c_str());
        }
        Ini.FlushChanges();
    }

#ifdef _WIN32
    if (MoveFileExA(TempName.c_str(), m_FileName.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) == 0)
    {
        CPath(m_FileName.c_str()).Delete(true);
        if (MoveFileA(TempName.c_str(), m_FileName.c_str()) == 0)
        {
            CPath(TempName.c_str()).Delete(true);
            return false;
        }
    }
#else
    if (std::rename(TempName.c_str(), m_FileName.c_str()) != 0)
    {
        CPath(TempName.c_str()).Delete(true);
        return false;
    }
#endif
    return true;
}
