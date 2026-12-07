// Core of the native additions: tiny libc, the NG block, file helpers, the profile saver and the UI_Refresh hook.
#include "nat.h"

extern "C" const int _fltused = 0;

extern "C"
{
    void *memcpy(void *d, const void *s, size_t n)
    {
        unsigned char *dd = (unsigned char *)d;
        const unsigned char *ss = (const unsigned char *)s;
        while (n--)
            *dd++ = *ss++;
        return d;
    }
    void *memmove(void *d, const void *s, size_t n)
    {
        unsigned char *dd = (unsigned char *)d;
        const unsigned char *ss = (const unsigned char *)s;
        if (dd < ss)
            while (n--)
                *dd++ = *ss++;
        else
        {
            dd += n;
            ss += n;
            while (n--)
                *--dd = *--ss;
        }
        return d;
    }
    void *memset(void *d, int c, size_t n)
    {
        unsigned char *dd = (unsigned char *)d;
        while (n--)
            *dd++ = (unsigned char)c;
        return d;
    }
    int memcmp(const void *a, const void *b, size_t n)
    {
        const unsigned char *x = (const unsigned char *)a, *y = (const unsigned char *)b;
        for (; n; --n, ++x, ++y)
            if (*x != *y)
                return *x < *y ? -1 : 1;
        return 0;
    }
    size_t strlen(const char *s)
    {
        size_t n = 0;
        while (s[n])
            ++n;
        return n;
    }
    int strcmp(const char *a, const char *b)
    {
        while (*a && *a == *b)
        {
            ++a;
            ++b;
        }
        return (unsigned char)*a - (unsigned char)*b;
    }
    char *strncpy(char *d, const char *s, size_t n)
    {
        size_t i = 0;
        for (; i < n && s[i]; ++i)
            d[i] = s[i];
        for (; i < n; ++i)
            d[i] = 0;
        return d;
    }
}

// minimal printf for the saver's log lines: %s %d %u %%
static int vfmt(char *out, int cap, const char *fmt, va_list ap)
{
    int n = 0;
    for (; *fmt && n < cap - 1; ++fmt)
    {
        if (*fmt != '%')
        {
            out[n++] = *fmt;
            continue;
        }
        ++fmt;
        char tmp[16];
        const char *s = 0;
        if (*fmt == 's')
        {
            s = va_arg(ap, const char *);
            if (!s)
                s = "(null)";
        }
        else if (*fmt == 'd' || *fmt == 'u')
        {
            long v = va_arg(ap, long);
            unsigned long uv;
            int neg = 0;
            if (*fmt == 'd' && v < 0)
            {
                neg = 1;
                uv = (unsigned long)(-v);
            }
            else
                uv = (unsigned long)v;
            int t = 15;
            tmp[t] = 0;
            do
            {
                tmp[--t] = (char)('0' + uv % 10);
                uv /= 10;
            } while (uv);
            if (neg)
                tmp[--t] = '-';
            s = tmp + t;
        }
        else if (*fmt == '%')
        {
            out[n++] = '%';
            continue;
        }
        else
            continue;
        while (*s && n < cap - 1)
            out[n++] = *s++;
    }
    out[n] = 0;
    return n;
}

extern "C" int _vsnprintf(char *buf, size_t count, const char *fmt, va_list args)
{
    return vfmt(buf, (int)count, fmt, args);
}

int NatStrICmp(const char *a, const char *b)
{
    for (;; ++a, ++b)
    {
        char x = *a, y = *b;
        if (x >= 'A' && x <= 'Z')
            x = (char)(x + 32);
        if (y >= 'A' && y <= 'Z')
            y = (char)(y + 32);
        if (x != y)
            return (unsigned char)x - (unsigned char)y;
        if (!x)
            return 0;
    }
}

// ---- file helpers (engine's own Win32-style layer) ---------------------------------------------------------------------
int NatRawWrite(const char *path, const unsigned char *buf, int size)
{
    const int h = pCreateFile(path, 0x40000000, 0, 0, 2, 0x80, 0);
    if (h == -1 || h == 0)
        return 0;
    int ok = 1;
    u64 pos = 0;
    int left = size;
    const unsigned char *p = buf;
    while (left > 0)
    {
        u32 iosb[2] = {0, 0};
        const u32 chunk = left > 0x1000 ? 0x1000 : (u32)left;
        const int st = pNtWriteFile(h, 0, 0, 0, iosb, p, chunk, &pos);
        if (st < 0 || iosb[1] != chunk)
        {
            ok = 0;
            break;
        }
        p += chunk;
        pos += chunk;
        left -= (int)chunk;
    }
    pCloseHandle(h);
    return ok;
}

unsigned NatNowMs()
{
    u64 t = 0;
    pKeQuerySystemTime(&t);
    return (unsigned)(t / 10000ULL);
}

// ---- the NG block -----------------------------------------------------------------------------------------------------
static void NgLogLine(const char *line);

static int EnvRead(const char *path, unsigned char *buf, int cap)
{
    const int h = pCreateFile(path, 0x80000000, 0, 0, 3, 0, 0);
    if (h == -1 || h == 0)
        return -1;
    u32 got = 0;
    const int ok = pReadFile(h, buf, (u32)cap, &got, 0);
    pCloseHandle(h);
    return ok ? (int)got : -1;
}
static unsigned EnvTick()
{
    return NatNowMs();
}
static int EnvSignin(int c)
{
    return (int)pSignin((u32)c);
}
static const char *EnvName()
{
    return Dvar_GetString("name");
}
static unsigned EnvLevelTime()
{
    return *(volatile unsigned *)(0x82D6A440 + 0x23C);
}
static int EnvWrite(const char *path, const unsigned char *buf, int size)
{
    return NatRawWrite(path, buf, size);
}
static const profsaver::Env SAVER_ENV = {EnvTick, EnvSignin, EnvName, EnvLevelTime, EnvRead, EnvWrite, NgLogLine};

static NG *NgIfReady()
{
    void *base = (void *)NG_BASE;
    if (pMmQueryAddressProtect(base) == 4 && *(volatile u32 *)base == NG_MAGIC)
        return (NG *)base;
    return 0;
}

NG *Ng()
{
    NG *g = NgIfReady();
    if (g)
        return g;
    if (pMmQueryAddressProtect((void *)NG_BASE) != 0) // somebody else owns the address: do nothing
        return 0;
    void *m = pVirtualAlloc((void *)NG_BASE, NG_SIZE, 0x3000, 4);
    if (m != (void *)NG_BASE)
        return 0;
    g = (NG *)m;
    memset(g, 0, NG_SIZE);
    new (&g->saver) profsaver::Saver();
    int n = 0;
    for (const char *p = PROFILE_BASE; *p; ++p)
        g->logPath[n++] = *p;
    const char *ln = "profile_stats_native.log";
    for (const char *p = ln; *p; ++p)
        g->logPath[n++] = *p;
    g->logPath[n] = 0;
    g->saver.Attach(&SAVER_ENV, (unsigned char *)0x85348C18, PROFILE_BASE);
    g->magic = NG_MAGIC;
    return g;
}

void *NgAlloc(NG *g, u32 size)
{
    size = (size + 15) & ~15u;
    const u32 cap = NG_SIZE - (u32)offsetof(NG, arena);
    if (g->arenaUsed + size > cap)
        return 0;
    void *p = g->arena + g->arenaUsed;
    g->arenaUsed += size;
    return p;
}

void NgLog(NG *g, const char *line)
{
    int n = (int)strlen(line);
    if (n > 200)
        n = 200;
    if (g->logLen + n + 12 > (int)sizeof(g->log))
    {
        const int half = g->logLen / 2;
        memmove(g->log, g->log + half, (size_t)(g->logLen - half));
        g->logLen -= half;
    }
    char num[12];
    u32 v = NatNowMs();
    int t = 11;
    num[t] = ' ';
    do
    {
        num[--t] = (char)('0' + v % 10);
        v /= 10;
    } while (v && t > 1);
    for (int i = t; i < 12; ++i)
        g->log[g->logLen++] = num[i];
    memcpy(g->log + g->logLen, line, (size_t)n);
    g->logLen += n;
    g->log[g->logLen++] = '\n';
    NatRawWrite(g->logPath, (const unsigned char *)g->log, g->logLen);
}

static void NgLogLine(const char *line)
{
    NG *g = NgIfReady();
    if (g)
        NgLog(g, line);
}

// ---- stats panel of the System Link menus -----------------------------------------------------------------------------
// The menus run "exec ui_xp.cfg" (root file -> mod ui_xp.cfg). waw_xp.gsc writes that file for the host at match end and
// a per-profile copy profiles\<key>_ui.cfg. Whenever the signed-in profile changes, put the right copy in place (or the
// signed-out / new-profile version: level 1, no stats, no statset lines) and run it at once so an open menu updates.
static const char UI_CFG_EMPTY[] =
    "set ui_sxp 0\nset ui_srk 0\nset ui_stat_rankxp 0\nset ui_stat_score 0\nset ui_stat_kills 0\nset ui_stat_deaths 0\n"
    "set ui_stat_headshots 0\nset ui_stat_assists 0\nset ui_stat_kill_streak 0\nset ui_stat_time_played_allies 0\n"
    "set ui_stat_time_played_opfor 0\nset ui_stat_time_played_other 0\nset ui_cac_unlocked 0\n"
    "set ui_lk_a \"set ui_hint_text Unlocked at Level 4\"\nset ui_lk_c \"set ui_hint_text Unlocked at Level 5\"\n"
    "set ui_lk_p \"set ui_hint_text Unlocked at Level 65\"\n";

static void NatUiStatsForProfile(const char *key)
{
    unsigned char buf[2048];
    int n = -1;
    if (key && key[0])
    {
        char path[profsaver::PATH_LEN];
        int p = 0;
        for (const char *s = PROFILE_BASE; *s && p < (int)sizeof(path) - 1; ++s)
            path[p++] = *s;
        for (const char *s = key; *s && p < (int)sizeof(path) - 1; ++s)
            path[p++] = *s;
        for (const char *s = "_ui.cfg"; *s && p < (int)sizeof(path) - 1; ++s)
            path[p++] = *s;
        path[p] = 0;
        n = EnvRead(path, buf, (int)sizeof(buf));
    }
    const unsigned char *src = buf;
    if (n <= 0 || n >= (int)sizeof(buf))
    {
        src = (const unsigned char *)UI_CFG_EMPTY;
        n = (int)sizeof(UI_CFG_EMPTY) - 1;
    }
    NatRawWrite(MOD_BASE "ui_xp.cfg", src, n);
    Cbuf_AddText(0, "exec ui_xp.cfg\n");
}

// ---- progression files, written outside matches --------------------------------------------------------------------------
// MW2 and online WaW never touch a file while a match runs. waw_xp.gsc used to read its XP file at match start and write three
// files at match end on the game thread (each file open stalls the game for a few hundred ms). Now the script only uses dvars:
//   ui_xpload  set here when a profile is read:  "xp sc ki de hs asst st tp"               (the 8 lines of the XP file)
//   ui_xpsave  set by the script at match end:   "xp rank sc ki de hs asst st tp cac lka lkc lkp key"
// and the files are written here once the level clock stands still (menus).
#define XP_TOKENS 14
#define XP_TOKEN_MAX 48
#define XP_IDLE_CHECKS 60

static int XpAdd(char *d, int n, int cap, const char *s)
{
    while (*s && n < cap - 1)
        d[n++] = *s++;
    d[n] = 0;
    return n;
}

// split on spaces; every token is 1..11 characters of 0-9 (the key, last token, is a-z 0-9 _). Returns the token count or -1.
static int XpSplit(const char *s, char tok[][XP_TOKEN_MAX], int want, int keyLast)
{
    int n = 0;
    while (*s)
    {
        while (*s == ' ')
            ++s;
        if (!*s)
            break;
        if (n >= want)
            return -1;
        int l = 0;
        const bool isKey = keyLast && n == want - 1;
        const int maxLen = isKey ? XP_TOKEN_MAX - 1 : 11; // numbers: up to 11 digits
        while (*s && *s != ' ')
        {
            if (l >= maxLen)
                return -1;
            const char c = *s;
            const bool digit = (c >= '0' && c <= '9');
            const bool keyc = (c >= 'a' && c <= 'z') || c == '_';
            if (isKey ? !(digit || keyc) : !digit)
                return -1;
            tok[n][l++] = c;
            ++s;
        }
        tok[n][l] = 0;
        ++n;
    }
    return n == want ? n : -1;
}

// the menu panel file, byte for byte what waw_xp.gsc uiCfg() wrote
static int XpBuildCfg(char *o, int cap, char tok[][XP_TOKEN_MAX])
{
    int n = 0;
    o[0] = 0;
    n = XpAdd(o, n, cap, "set ui_sxp ");              n = XpAdd(o, n, cap, tok[0]);
    n = XpAdd(o, n, cap, "\nset ui_srk ");            n = XpAdd(o, n, cap, tok[1]);
    n = XpAdd(o, n, cap, "\nset ui_stat_rankxp ");    n = XpAdd(o, n, cap, tok[0]);
    n = XpAdd(o, n, cap, "\nset ui_stat_score ");     n = XpAdd(o, n, cap, tok[2]);
    n = XpAdd(o, n, cap, "\nset ui_stat_kills ");     n = XpAdd(o, n, cap, tok[3]);
    n = XpAdd(o, n, cap, "\nset ui_stat_deaths ");    n = XpAdd(o, n, cap, tok[4]);
    n = XpAdd(o, n, cap, "\nset ui_stat_headshots "); n = XpAdd(o, n, cap, tok[5]);
    n = XpAdd(o, n, cap, "\nset ui_stat_assists ");   n = XpAdd(o, n, cap, tok[6]);
    n = XpAdd(o, n, cap, "\nset ui_stat_kill_streak "); n = XpAdd(o, n, cap, tok[7]);
    n = XpAdd(o, n, cap, "\nset ui_stat_time_played_allies "); n = XpAdd(o, n, cap, tok[8]);
    n = XpAdd(o, n, cap, "\nset ui_stat_time_played_opfor 0\nset ui_stat_time_played_other 0\nset ui_cac_unlocked ");
    n = XpAdd(o, n, cap, tok[9]);
    n = XpAdd(o, n, cap, "\nstatset 252 ");           n = XpAdd(o, n, cap, tok[1]);
    n = XpAdd(o, n, cap, "\nstatset 251 ");           n = XpAdd(o, n, cap, tok[1]);
    n = XpAdd(o, n, cap, "\nstatset 2301 ");          n = XpAdd(o, n, cap, tok[0]);
    n = XpAdd(o, n, cap, "\nset ui_lk_a \"set ui_hint_text Unlocked at Level "); n = XpAdd(o, n, cap, tok[10]);
    n = XpAdd(o, n, cap, "\"\nset ui_lk_c \"set ui_hint_text Unlocked at Level "); n = XpAdd(o, n, cap, tok[11]);
    n = XpAdd(o, n, cap, "\"\nset ui_lk_p \"set ui_hint_text Unlocked at Level "); n = XpAdd(o, n, cap, tok[12]);
    n = XpAdd(o, n, cap, "\"\n");
    return n;
}

// the XP file: xp score kills deaths headshots assists streak time, one per line (the 8 lines loadXP read)
static int XpBuildFile(char *o, int cap, char tok[][XP_TOKEN_MAX])
{
    static const int order[8] = {0, 2, 3, 4, 5, 6, 7, 8};
    int n = 0;
    o[0] = 0;
    for (int i = 0; i < 8; ++i)
    {
        n = XpAdd(o, n, cap, tok[order[i]]);
        n = XpAdd(o, n, cap, "\n");
    }
    return n;
}

// "set ui_xpload "..."" with the 8 XP file lines on one line (or an empty value when the file is not usable)
static void XpPublishLoad(const char *text, int len)
{
    char cmd[160];
    int n = XpAdd(cmd, 0, sizeof(cmd), "set ui_xpload \"");
    int lines = 0;
    for (int i = 0; i < len && n < (int)sizeof(cmd) - 4; ++i)
    {
        const char c = text[i];
        if (c == '\n')
        {
            ++lines;
            cmd[n++] = ' ';
        }
        else if (c >= '0' && c <= '9')
            cmd[n++] = c;
        else
        {
            lines = -100; // anything else in the file: do not trust it
            break;
        }
    }
    cmd[n] = 0;
    if (lines != 8)
        n = XpAdd(cmd, 0, sizeof(cmd), "set ui_xpload \"");
    n = XpAdd(cmd, n, sizeof(cmd), "\"\n");
    Cbuf_AddText(0, cmd);
}

static void XpPaths(const char *key, char *xp, char *cfg, int cap)
{
    int n = XpAdd(xp, 0, cap, MOD_BASE "scriptdata\\xp_");
    XpAdd(xp, n, cap, key);
    XpAdd(xp, strlen(xp), cap, ".txt");
    n = XpAdd(cfg, 0, cap, PROFILE_BASE);
    n = XpAdd(cfg, n, cap, key);
    XpAdd(cfg, n, cap, "_ui.cfg");
}

// a profile was just signed in: hand its XP file to the script (it reads it at match start). A save of this profile that
// is still waiting (script set ui_xpsave, files not written yet) is newer than the file and stays.
static void XpOnProfile(NG *g, const char *key)
{
    const char *pending = Dvar_GetString("ui_xpsave");
    char cur[XP_TOKENS][XP_TOKEN_MAX];
    if (key && key[0] && pending && pending[0] && XpSplit(pending, cur, XP_TOKENS, 1) == XP_TOKENS && strcmp(cur[13], key) == 0)
    {
        g->xpLast[0] = 0; // the idle check writes it
        return;
    }
    strncpy(g->xpLast, pending ? pending : "", sizeof(g->xpLast) - 1);
    g->xpLast[sizeof(g->xpLast) - 1] = 0;
    unsigned char buf[256];
    int n = -1;
    if (key && key[0])
    {
        char xp[profsaver::PATH_LEN], cfg[profsaver::PATH_LEN];
        XpPaths(key, xp, cfg, sizeof(xp));
        n = EnvRead(xp, buf, (int)sizeof(buf));
    }
    if (n > 0 && n < (int)sizeof(buf))
        XpPublishLoad((const char *)buf, n);
    else
        XpPublishLoad("", 0);
}

// the script handed over a new save (ui_xpsave): write it after XP_IDLE_CHECKS frames, long enough that the match end
// screen is up and short enough that the files are in place before the after action report opens (it reads ui_xp.cfg)
static void XpTick(NG *g, const char *key)
{
    if (!key || !key[0])
        return;
    const char *s = Dvar_GetString("ui_xpsave");
    if (!s || !s[0] || strcmp(s, g->xpLast) == 0)
    {
        g->xpIdle = 0;
        return;
    }
    if (g->xpIdle < XP_IDLE_CHECKS)
    {
        ++g->xpIdle;
        return;
    }
    g->xpIdle = 0;
    strncpy(g->xpLast, s, sizeof(g->xpLast) - 1); // handled once, whatever happens below
    g->xpLast[sizeof(g->xpLast) - 1] = 0;

    char tok[XP_TOKENS][XP_TOKEN_MAX];
    if (XpSplit(s, tok, XP_TOKENS, 1) != XP_TOKENS || strcmp(tok[13], key) != 0)
    {
        NgLog(g, "xp save ignored: bad text or other profile");
        return;
    }
    char xpf[profsaver::PATH_LEN], cfgf[profsaver::PATH_LEN], file[160], cfg[900];
    XpPaths(key, xpf, cfgf, sizeof(xpf));
    const int fn = XpBuildFile(file, sizeof(file), tok);
    const int cn = XpBuildCfg(cfg, sizeof(cfg), tok);
    const int a = NatRawWrite(xpf, (const unsigned char *)file, fn);
    const int b = NatRawWrite(cfgf, (const unsigned char *)cfg, cn);
    const int c = NatRawWrite(MOD_BASE "ui_xp.cfg", (const unsigned char *)cfg, cn);
    // no exec of ui_xp.cfg here: the old script never ran it at save time (the menus run it when they open); running it while the
    // after-match report is up changes the values the report bar shows.
    XpPublishLoad(file, fn);
    NgLog(g, (a && b && c) ? "xp save written" : "xp save: a file could not be written");
}

// The game's own stats-download popup (code_post_gfx_mp.ff "popup_gettingdata", text set to the stock WaW string
// "READING SAVE DEVICE"), opened/closed with the same engine calls the online stats read uses (0x822EDED8 / 0x822EE4AC).
typedef void (*UiMenuByName_t)(int localClientNum, const char *menuName);
static const UiMenuByName_t pUI_OpenMenu = (UiMenuByName_t)0x8229F748;
static const UiMenuByName_t pUI_CloseMenu = (UiMenuByName_t)0x8229F760;
static const unsigned RSD_MIN_MS = 1000;

// System Link only, and once per game launch for a profile. MW2 reads the offline stats (with this popup) only while
// they are not loaded yet (TU0 0x8233BE90: reads when the loaded flag, 0x82279180(controller,1), is 0), so going back
// into System Link shows nothing. Here: shown the first time the System Link menu opens with a profile signed in or
// being read; a different profile gets it once too. Closed like MW2's UI_ReadingSaveDevice end (0x822DF4C0): once the
// read is done, never before 1 second. Never on the Multiplayer menu or at boot.
static void NatReadingPopup(NG *g)
{
    const char *pending = g->saver.Pending();
    const bool loading = pending[0] && strcmp(pending, g->saver.Profile()) != 0; // signed in, profile not read yet
    const char *who = loading ? pending : g->saver.Profile();
    const unsigned now = NatNowMs();
    bool want = false;
    if (g->rsdRequest)
    {
        g->rsdRequest = 0;
        want = who[0] != 0;
    }
    if (loading && !g->rsdOpen && Menu_IsMenuOpenAndVisible(0, "systemlink_popup"))
        want = true;
    if (want && strcmp(who, g->rsdShown) == 0)
        want = false; // already shown for this profile since the game started
    if (want && !g->rsdOpen)
    {
        strncpy(g->rsdShown, who, profsaver::KEY_LEN - 1);
        g->rsdShown[profsaver::KEY_LEN - 1] = 0;
        pUI_OpenMenu(0, "popup_gettingdata");
        g->rsdOpen = 1;
        g->rsdSince = now;
    }
    else if (!loading && g->rsdOpen && now - g->rsdSince >= RSD_MIN_MS)
    {
        pUI_CloseMenu(0, "popup_gettingdata");
        g->rsdOpen = 0;
    }
}

void NatTick()
{
    NG *g = Ng();
    if (!g)
        return;
    g->saver.Tick();
    NatReadingPopup(g);
    const char *key = g->saver.Profile();
    XpTick(g, key);
    if (!g->uiKeyValid || strcmp(key, g->uiKey) != 0)
    {
        strncpy(g->uiKey, key, profsaver::KEY_LEN - 1);
        g->uiKey[profsaver::KEY_LEN - 1] = 0;
        g->uiKeyValid = 1;
        NatUiStatsForProfile(g->uiKey);
        XpOnProfile(g, g->uiKey);
        NgLog(g, key[0] ? "stats panel: profile file" : "stats panel: signed out");
    }
}

// ---- hooks ------------------------------------------------------------------------------------------------------------
extern "C" int hook_UI_Refresh(int localClientNum)
{
    NatTick();
    return ORIG(UI_Refresh, int (*)(int))(localClientNum);
}
