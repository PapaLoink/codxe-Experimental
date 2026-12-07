#pragma once

// Per-profile offline stat saver: pure logic, no engine or codxe dependencies, so it is unit tested on the PC
// (tests/profile_saver_test.cpp). profile_stats.cpp wires it to the real game.
//
// Rules (MW2 style): the whole persistent stat block (8 KB) is copied to / from one file per profile.
//  - no heap use at all (fixed buffers): the saver runs in a game thread while codxe can unload under it
//  - nothing is read or written while a match is running (the level clock moves)
//  - the file is only written when the block really changed, after the menus have been still for a moment
//  - a text profile (.stats/.grants, older format) is only imported when no .mpdata exists yet. Importing the
//    grants on every launch re-applied default values to every stat the player had set to 0 (class slot "none")

#include <string.h>
#include <stdio.h>
#include <stdarg.h>

namespace profsaver
{

const int STAT_SIZE = 0x2000;
const int MAX_STAT = 3499;
const int KEY_LEN = 48;
const int PATH_LEN = 300;
const int TEXT_CAP = 16384;

struct Env
{
    unsigned (*tickMs)();                                              // monotonic milliseconds
    int (*signinState)(int controller);                                // 0 = not signed in
    const char *(*playerName)();                                       // profile name (may be empty/NULL)
    unsigned (*levelTime)();                                           // level clock, moves only during a match
    int (*readFile)(const char *path, unsigned char *buf, int cap);    // bytes read, -1 = missing
    int (*writeFile)(const char *path, const unsigned char *buf, int size); // 1 = ok
    void (*log)(const char *line);
};

// ------------------------------------------------------------------------------------------ stat block layout
inline void PutStat(unsigned char *block, int stat, int value)
{
    if (stat <= 0 || stat >= MAX_STAT)
        return;
    if (stat < 2000)
    {
        block[4 + stat] = (unsigned char)value;
        return;
    }
    const int off = (stat - 1499) * 4;
    block[off + 0] = (unsigned char)(value >> 24);
    block[off + 1] = (unsigned char)(value >> 16);
    block[off + 2] = (unsigned char)(value >> 8);
    block[off + 3] = (unsigned char)value;
}

inline int GetStat(const unsigned char *block, int stat)
{
    if (stat <= 0 || stat >= MAX_STAT)
        return 0;
    if (stat < 2000)
        return block[4 + stat];
    const int off = (stat - 1499) * 4;
    return (int)(((unsigned)block[off] << 24) | ((unsigned)block[off + 1] << 16) | ((unsigned)block[off + 2] << 8) |
                 (unsigned)block[off + 3]);
}

inline int CountNonZero(const unsigned char *block)
{
    int n = 0;
    for (int i = 0; i < STAT_SIZE; ++i)
        if (block[i])
            ++n;
    return n;
}

// "name" -> lower case a-z0-9, everything else "_"
inline void SanitizeKey(const char *name, char *out, int cap)
{
    int n = 0;
    if (name)
    {
        for (; *name && n < cap - 1; ++name, ++n)
        {
            char c = *name;
            if (c >= 'A' && c <= 'Z')
                c = (char)(c - 'A' + 'a');
            out[n] = ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) ? c : '_';
        }
    }
    out[n] = '\0';
}

// "id value" lines. onlyIfZero: a stat is only written when it is currently 0.
inline int ApplyText(unsigned char *block, const char *text, int len, bool onlyIfZero)
{
    int applied = 0;
    int p = 0;
    while (p < len)
    {
        int stat = 0, value = 0, got = 0;
        // parse "int int" by hand (no sscanf: no CRT state, no surprises)
        int q = p;
        while (q < len && (text[q] == ' ' || text[q] == '\t'))
            ++q;
        int s0 = q;
        while (q < len && text[q] >= '0' && text[q] <= '9')
            stat = stat * 10 + (text[q++] - '0');
        if (q > s0)
            ++got;
        while (q < len && (text[q] == ' ' || text[q] == '\t'))
            ++q;
        bool neg = false;
        if (q < len && text[q] == '-')
        {
            neg = true;
            ++q;
        }
        int v0 = q;
        while (q < len && text[q] >= '0' && text[q] <= '9')
            value = value * 10 + (text[q++] - '0');
        if (q > v0)
            ++got;
        if (neg)
            value = -value;
        if (got == 2 && stat > 0 && stat < MAX_STAT)
        {
            if (!onlyIfZero || GetStat(block, stat) == 0)
            {
                PutStat(block, stat, value);
                ++applied;
            }
        }
        while (q < len && text[q] != '\n')
            ++q;
        p = q + 1;
    }
    return applied;
}

// ------------------------------------------------------------------------------------------------ saver
class Saver
{
  public:
    static const unsigned EVAL_INTERVAL_MS = 500;
    static const unsigned KEY_STABLE_MS = 3000;
    static const unsigned SAVE_CHECK_MS = 1000;
    static const int IDLE_CHECKS_BEFORE_SAVE = 3;

    Saver() : m_env(0), m_block(0)
    {
        m_base[0] = '\0';
        Reset();
    }

    void Attach(const Env *env, unsigned char *block, const char *basePath)
    {
        m_env = env;
        m_block = block;
        strncpy(m_base, basePath ? basePath : "", PATH_LEN - 1);
        m_base[PATH_LEN - 1] = '\0';
        Reset();
    }

    // A game launch must start exactly like the first one (codxe stays loaded between launches).
    void Reset()
    {
        m_haveSnapshot = false;
        memset(m_snapshot, 0, sizeof(m_snapshot));
        m_profile[0] = '\0';
        m_pending[0] = '\0';
        m_pendingSince = 0;
        m_lastCheck = 0;
        m_lastEval = 0;
        m_lastLevelTime = 0;
        m_idle = 0;
        m_evalStarted = false;
    }

    const char *Profile() const
    {
        return m_profile;
    }
    // a newly signed-in profile that is waiting to be loaded ("" when nothing is waiting)
    const char *Pending() const
    {
        return m_pending;
    }

    void Tick()
    {
        if (!m_env || !m_block)
            return;
        const unsigned now = m_env->tickMs();
        if (m_evalStarted && now - m_lastEval < EVAL_INTERVAL_MS)
            return;
        m_evalStarted = true;
        m_lastEval = now;

        bool signedIn = false;
        for (int i = 0; i < 4; ++i)
        {
            if (m_env->signinState(i) != 0)
            {
                signedIn = true;
                break;
            }
        }

        char key[KEY_LEN];
        key[0] = '\0';
        const char *name = m_env->playerName();
        if (signedIn && name && *name)
            SanitizeKey(name, key, KEY_LEN);

        if (strcmp(key, m_profile) != 0)
        {
            // the name dvar can flicker during menu loads: only switch once the new key has been stable
            if (strcmp(key, m_pending) != 0)
            {
                strncpy(m_pending, key, KEY_LEN - 1);
                m_pending[KEY_LEN - 1] = '\0';
                m_pendingSince = now;
                return;
            }
            if (now - m_pendingSince < KEY_STABLE_MS)
                return;
            SwitchProfile(key);
            m_pending[0] = '\0';
            return;
        }
        m_pending[0] = '\0';

        if (!m_profile[0] || !m_haveSnapshot)
            return;

        // The game only sends the real stats to the server ("stats" packets, client 0x821B5918) when the controller's
        // "stats ready" byte (+0x4219) is set; otherwise it sends 7 packets of zeros (memset at 0x821B5B3C) and every
        // custom class reads as empty. Online, the storage read sets it (0x822EE484: +0x4219 = 1, +0x4218 = 0). Offline that
        // read never finishes, so mark the stats we loaded from file as ready, the same way.
        if (m_block[0x4219] == 0)
        {
            m_block[0x4219] = 1;
            m_block[0x4218] = 0;
            Say("marked stats ready for '%s'", m_profile);
        }

        // MW2 never touches its stat files while a game is running: the level clock only moves during a match
        const unsigned lt = m_env->levelTime();
        const bool running = (lt != m_lastLevelTime);
        m_lastLevelTime = lt;
        if (running)
        {
            m_idle = 0;
            return;
        }
        if (m_idle < IDLE_CHECKS_BEFORE_SAVE)
        {
            ++m_idle;
            return;
        }

        if (now - m_lastCheck < SAVE_CHECK_MS)
            return;
        m_lastCheck = now;

        if (memcmp(m_block, m_snapshot, STAT_SIZE) == 0)
            return;

        const int nowCount = CountNonZero(m_block), before = CountNonZero(m_snapshot);
        if (LooksWiped(before, nowCount))
        {
            // the game wiped the block: put the saved stats back instead of saving the empty block
            Say("block wiped (%d non-zero, was %d): restoring '%s'", nowCount, before, m_profile);
            memcpy(m_block, m_snapshot, STAT_SIZE);
            return;
        }

        Path(m_profile, "mpdata");
        if (m_env->writeFile(m_path, m_block, STAT_SIZE))
        {
            memcpy(m_snapshot, m_block, STAT_SIZE);
            Say("saved '%s' (%d non-zero bytes)", m_profile, nowCount);
        }
        else
            Say("save of '%s' FAILED", m_profile);
    }

    static bool LooksWiped(int before, int now)
    {
        return before > 40 && now * 2 < before;
    }

  private:
    void Say(const char *fmt, ...);

    void Path(const char *key, const char *ext)
    {
        // base ends with a path separator
        int n = 0;
        for (const char *p = m_base; *p && n < PATH_LEN - 1; ++p)
            m_path[n++] = *p;
        for (const char *p = key; *p && n < PATH_LEN - 1; ++p)
            m_path[n++] = *p;
        if (n < PATH_LEN - 1)
            m_path[n++] = '.';
        for (const char *p = ext; *p && n < PATH_LEN - 1; ++p)
            m_path[n++] = *p;
        m_path[n] = '\0';
    }

    void SwitchProfile(const char *newKey)
    {
        Say("switch '%s' -> '%s'", m_profile, newKey);
        // write the outgoing profile if its block changed and does not look wiped
        if (m_profile[0] && m_haveSnapshot && memcmp(m_block, m_snapshot, STAT_SIZE) != 0)
        {
            const int now = CountNonZero(m_block), before = CountNonZero(m_snapshot);
            if (!LooksWiped(before, now))
            {
                Path(m_profile, "mpdata");
                m_env->writeFile(m_path, m_block, STAT_SIZE);
            }
            else
                Say("not saving '%s': block looks wiped (%d non-zero, was %d)", m_profile, now, before);
        }

        strncpy(m_profile, newKey, KEY_LEN - 1);
        m_profile[KEY_LEN - 1] = '\0';
        m_haveSnapshot = false;
        if (m_profile[0])
            Load(m_profile);
        else
            memset(m_block, 0, STAT_SIZE);
    }

    void Load(const char *key)
    {
        memset(m_block, 0, STAT_SIZE);
        Path(key, "mpdata");
        const int n = m_env->readFile(m_path, m_tmp, STAT_SIZE);
        int stats = 0, grants = 0;
        const bool have = (n == STAT_SIZE);
        if (have)
        {
            memcpy(m_block, m_tmp, STAT_SIZE);
            // keep the previous session's file as the last known good copy
            Path(key, "mpdata.bak");
            m_env->writeFile(m_path, m_tmp, STAT_SIZE);
        }
        else
        {
            // no raw file yet: take over the older text-format profile once (never again afterwards)
            Path(key, "stats");
            int tn = m_env->readFile(m_path, (unsigned char *)m_text, TEXT_CAP - 1);
            if (tn > 0)
                stats = ApplyText(m_block, m_text, tn, false);
            Path(key, "grants");
            tn = m_env->readFile(m_path, (unsigned char *)m_text, TEXT_CAP - 1);
            if (tn > 0)
                grants = ApplyText(m_block, m_text, tn, true);
            Path(key, "mpdata");
            m_env->writeFile(m_path, m_block, STAT_SIZE);
        }
        memcpy(m_snapshot, m_block, STAT_SIZE);
        m_haveSnapshot = true;
        m_lastLevelTime = m_env->levelTime();
        m_idle = 0;
        Say("loaded '%s': file %s, %d text stats, %d grants, %d non-zero bytes", key, have ? "yes" : "no", stats,
            grants, CountNonZero(m_block));
    }

    const Env *m_env;
    unsigned char *m_block;
    char m_base[PATH_LEN];
    char m_path[PATH_LEN];
    char m_profile[KEY_LEN];
    char m_pending[KEY_LEN];
    unsigned m_pendingSince;
    unsigned m_lastCheck;
    unsigned m_lastEval;
    unsigned m_lastLevelTime;
    int m_idle;
    bool m_evalStarted;
    bool m_haveSnapshot;
    unsigned char m_snapshot[STAT_SIZE];
    unsigned char m_tmp[STAT_SIZE];
    char m_text[TEXT_CAP];
};

inline void Saver::Say(const char *fmt, ...)
{
    if (!m_env || !m_env->log)
        return;
    char line[200];
    va_list args;
    va_start(args, fmt);
    _vsnprintf(line, sizeof(line) - 1, fmt, args);
    va_end(args);
    line[sizeof(line) - 1] = '\0';
    m_env->log(line);
}

} // namespace profsaver
