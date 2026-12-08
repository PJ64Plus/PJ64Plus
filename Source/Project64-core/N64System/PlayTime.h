#pragma once

#include <stdint.h>
#include <string>
#include <map>

#include <Common/CriticalSection.h>
#include <Common/HighResTimeStamp.h>

// Tracks how long each game has been played and persists the totals to
// Config\PlayTime.ini. Sessions are keyed by the same identifier the settings
// system uses for per-game settings (CRC1-CRC2-C:<country>), so the totals
// survive renaming or moving a ROM.
class CPlayTime
{
public:
    CPlayTime(void);
    ~CPlayTime(void);

    void Initialize(void);
    void CleanUp(void);

    void StartSession(const char * Ident);
    void Tick(void);
    void PauseSession(void);
    void ResumeSession(void);
    void EndSession(void);

    uint64_t GetSeconds(const char * Ident) const;

    static std::string Ident(uint32_t Crc1, uint32_t Crc2, uint8_t Country);
    // Human readable form ("2h 05m", "42m", "<1m"), empty when never played.
    static std::string Format(uint64_t Seconds);
    // Same as Format, but includes seconds ("2h 05m 09s", "42m 13s", "7s").
    static std::string FormatWithSeconds(uint64_t Seconds);

private:
    void TickLocked(void);
    void WriteCheckpointLocked(void);
    void RecoverCheckpointLocked(void);
    void DeleteCheckpointLocked(void);
    bool SaveIfDirtyLocked(void);
    void FinishSession(void);
    void Load(void);
    bool Save(void);

    mutable CriticalSection m_CS;
    std::map<std::string, uint64_t> m_Times;
    std::string m_FileName;
    std::string m_CheckpointFile;
    std::string m_SessionIdent;
    HighResTimeStamp m_Last;
    uint64_t m_AccumUs;
    uint64_t m_SinceCheckpointUs;
    uint64_t m_CheckpointSeconds;
    bool m_SessionActive;
    bool m_Paused;
    bool m_Dirty;
    bool m_CheckpointRecovered;
};

extern CPlayTime * g_PlayTime;
