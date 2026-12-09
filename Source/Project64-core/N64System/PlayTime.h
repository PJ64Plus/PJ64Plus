#pragma once

#include <stdint.h>
#include <string>
#include <map>
#include <vector>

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

    struct GAME_STATS
    {
        uint64_t TotalSeconds;
        uint64_t Launches;
        uint64_t FirstRunStart;
        uint64_t FirstRunEnd;
        uint64_t FirstRunSeconds;
        uint64_t LastRunStart;
        uint64_t LastRunEnd;
        uint64_t LastRunSeconds;
        uint64_t LongestRunStart;
        uint64_t LongestRunEnd;
        uint64_t LongestRunSeconds;
        // Duration in seconds of the most recent runs, oldest first.
        std::vector<uint64_t> RecentRuns;

        GAME_STATS(void) :
            TotalSeconds(0),
            Launches(0),
            FirstRunStart(0),
            FirstRunEnd(0),
            FirstRunSeconds(0),
            LastRunStart(0),
            LastRunEnd(0),
            LastRunSeconds(0),
            LongestRunStart(0),
            LongestRunEnd(0),
            LongestRunSeconds(0)
        {
        }
    };
    // Fills in the totals and session statistics for a game. Times are Unix
    // timestamps (local time when displayed); 0 means the value was never set.
    void GetGameStats(const char * Ident, GAME_STATS & Stats) const;

    static std::string Ident(uint32_t Crc1, uint32_t Crc2, uint8_t Country);
    // Human readable form ("2h 05m", "42m", "<1m"), empty when never played.
    static std::string Format(uint64_t Seconds);
    // Same as Format, but includes seconds ("2h 05m 09s", "42m 13s", "7s").
    static std::string FormatWithSeconds(uint64_t Seconds);
    // Local timestamp ("2026-12-09 14:02:11"), empty for 0.
    static std::string FormatTimestamp(uint64_t UnixTime);

private:
    struct GAME_RECORD
    {
        uint64_t FirstRunStart;
        uint64_t FirstRunEnd;
        uint64_t FirstRunSeconds;
        uint64_t LastRunStart;
        uint64_t LastRunEnd;
        uint64_t LastRunSeconds;
        uint64_t LongestRunStart;
        uint64_t LongestRunEnd;
        uint64_t LongestRunSeconds;
        uint64_t Launches;
        std::vector<uint64_t> RecentRuns;

        GAME_RECORD(void) :
            FirstRunStart(0),
            FirstRunEnd(0),
            FirstRunSeconds(0),
            LastRunStart(0),
            LastRunEnd(0),
            LastRunSeconds(0),
            LongestRunStart(0),
            LongestRunEnd(0),
            LongestRunSeconds(0),
            Launches(0)
        {
        }
    };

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
    std::map<std::string, GAME_RECORD> m_Stats;
    std::string m_FileName;
    std::string m_CheckpointFile;
    std::string m_SessionIdent;
    HighResTimeStamp m_Last;
    uint64_t m_AccumUs;
    uint64_t m_SinceCheckpointUs;
    uint64_t m_CheckpointSeconds;
    uint64_t m_SessionStart;
    bool m_SessionActive;
    bool m_Paused;
    bool m_Dirty;
    bool m_CheckpointRecovered;
};

extern CPlayTime * g_PlayTime;
