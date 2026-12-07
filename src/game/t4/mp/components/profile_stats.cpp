#include "pch.h"
#include <stdarg.h>
#include "events.h"
#include "profile_stats.h"
#include "profile_saver.h"

namespace t4
{
namespace mp
{
namespace
{
// Offline per-profile stats, MW2 style. All logic lives in profile_saver.h (unit tested on the PC); this file only
// connects it to the game: stat block address, sign-in state, profile name, level clock and files.
//
// WaW keeps the persistent stat block of controller 0 at 0x85348C18 (0x2000 bytes; stats 1..1999 are bytes at
// offset 4 + stat, 2000..3498 big-endian ints at (stat - 1499) * 4).
const uintptr_t STAT_BASE = 0x85348C18;
const uintptr_t LEVEL_TIME_ADDR = 0x82D6A440 + 0x23C; // level time in ms, only advances while a match is running

// The game's own XamUserGetSigninState import thunk (0 = not signed in, 1 = local, 2 = Live).
auto GameGetSigninState = reinterpret_cast<unsigned long (*)(unsigned long)>(0x823900E0);

// codxe stays loaded between game launches and the game's threads can still run while the plugin unloads: the saver
// uses fixed buffers only (no heap), and the unload just switches it off.
profsaver::Saver g_saver;
volatile bool g_active = false;
char g_base[profsaver::PATH_LEN];
char g_logPath[profsaver::PATH_LEN];

unsigned EnvTick()
{
    return static_cast<unsigned>(GetTickCount());
}

int EnvSignin(int controller)
{
    return static_cast<int>(GameGetSigninState(static_cast<unsigned long>(controller)));
}

const char *EnvName()
{
    return Dvar_GetString("name");
}

unsigned EnvLevelTime()
{
    return *reinterpret_cast<volatile unsigned *>(LEVEL_TIME_ADDR);
}

int EnvRead(const char *path, unsigned char *buf, int cap)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return -1;
    const int n = static_cast<int>(fread(buf, 1, static_cast<size_t>(cap), f));
    fclose(f);
    return n;
}

int EnvWrite(const char *path, const unsigned char *buf, int size)
{
    return filesystem::write_file_to_disk(path, reinterpret_cast<const char *>(buf), static_cast<size_t>(size));
}

void EnvLog(const char *line)
{
    FILE *f = fopen(g_logPath, "at");
    if (!f)
        return;
    fprintf(f, "%u %s\n", static_cast<unsigned>(GetTickCount()), line);
    fclose(f);
}

const profsaver::Env g_env = {EnvTick, EnvSignin, EnvName, EnvLevelTime, EnvRead, EnvWrite, EnvLog};

// UI refresh callback. Cheap: the saver itself only looks at the sign-in state twice a second.
void TickThunk()
{
    if (!g_active)
        return;
    g_saver.Tick();
}
} // namespace

void ProfileStats_OnMenuOpen()
{
}

profile_stats::profile_stats()
{
    g_active = false;

    const std::string base = Config::GetModBasePath() + "\\profiles\\";
    strncpy(g_base, base.c_str(), sizeof(g_base) - 1);
    g_base[sizeof(g_base) - 1] = '\0';
    _snprintf(g_logPath, sizeof(g_logPath) - 1, "%sprofile_stats.log", g_base);
    g_logPath[sizeof(g_logPath) - 1] = '\0';

    g_saver.Attach(&g_env, reinterpret_cast<unsigned char *>(STAT_BASE), g_base);
    g_active = true;

    Events::OnUIRefresh(TickThunk);
}

profile_stats::~profile_stats()
{
    // do not touch any state here: a game thread may be inside Tick right now. The next launch resets everything.
    g_active = false;
}

} // namespace mp
} // namespace t4
