// Native port of codxe's gsc_loader.cpp, gsc_functions.cpp and gsc_client_methods.cpp (+ the GSC-facing bot methods of
// sv_bots.cpp). No CRT, no heap: the engine's own file layer and the NG arena are used.
#include "nat.h"

namespace t4
{
namespace mp
{
bool SV_IsClientBot(unsigned int clientNum)
{
    return svsHeader->clients[clientNum].header.netchan.remoteAddress.type == NA_BOT;
}
void BotBrain_SetAttacker(int clientNum, gentity_s *attacker); // nat_brain.cpp
void BotBrain_SetScriptEnemy(int clientNum, gentity_s *ent);   // nat_brain.cpp
void BotBrain_ClearScriptEnemy(int clientNum);                 // nat_brain.cpp
void BotBrain_SetScriptGoal(int clientNum, const float *origin, float radius);
void BotBrain_ClearScriptGoal(int clientNum);
int BotBrain_EnemyNum(int clientNum);
int BotBrain_EnemyVisible(int clientNum);
} // namespace mp
} // namespace t4

// ---- path helpers --------------------------------------------------------------------------------------------------------
// "game:\_codxe\mods\bot_warfare\" + rel (forward slashes become backslashes). Absolute paths (X: ...) are kept.
static int BuildPath(char *out, int cap, const char *rel)
{
    int n = 0;
    if (!((rel[0] && rel[1] == ':') || (rel[0] == 'g' && rel[1] == 'a')))
    {
        for (const char *p = MOD_BASE; *p && n < cap - 1; ++p)
            out[n++] = *p;
    }
    for (const char *p = rel; *p && n < cap - 1; ++p)
        out[n++] = (*p == '/') ? '\\' : *p;
    out[n] = 0;
    return n;
}

// ---- GSC override loader -----------------------------------------------------------------------------------------------
extern "C" char *hook_Scr_AddSourceBuffer(scriptInstance_t inst, const char *filename, const char *extFilename,
                                          const char *codePos, bool archive)
{
    typedef char *(*Fn)(scriptInstance_t, const char *, const char *, const char *, bool);
    Fn orig = ORIG(Scr_AddSourceBuffer, Fn);
    if (extFilename && *extFilename)
    {
        char path[260];
        BuildPath(path, sizeof(path), extFilename);
        const int h = pCreateFile(path, 0x80000000, 0, 0, 3, 0, 0);
        if (h != -1 && h != 0)
        {
            const u32 size = pGetFileSize(h, 0);
            if (size != 0 && size != 0xFFFFFFFFu && size < 0x400000)
            {
                char *buf = (char *)Hunk_AllocateTempMemoryHighInternal((int)size + 1);
                if (buf)
                {
                    u32 got = 0;
                    const int ok = pReadFile(h, buf, size, &got, 0);
                    pCloseHandle(h);
                    if (ok && got == size)
                    {
                        buf[size] = 0;
                        return buf;
                    }
                    return orig(inst, filename, extFilename, codePos, archive);
                }
            }
            pCloseHandle(h);
        }
    }
    return orig(inst, filename, extFilename, codePos, archive);
}

// ---- script file builtins ------------------------------------------------------------------------------------------------
static void ScrFilesCloseAll(NG *g)
{
    for (int i = 0; i < MAX_SCRIPT_FILEHANDLES; ++i)
    {
        if (g->files[i].h)
            pCloseHandle(g->files[i].h);
        memset(&g->files[i], 0, sizeof(ScriptFile));
    }
}

static ScriptFile *FileFromArg(NG *g, const char *who, int mode)
{
    const int fh = Scr_GetInt(0, SCRIPTINSTANCE_SERVER, 0, -1);
    if (fh < 1 || fh > MAX_SCRIPT_FILEHANDLES)
        Scr_Error("invalid filehandle", SCRIPTINSTANCE_SERVER);
    ScriptFile *f = &g->files[fh - 1];
    if (!f->h)
        Scr_Error("filehandle is not open", SCRIPTINSTANCE_SERVER);
    (void)who;
    (void)mode;
    return f;
}

static void GScr_FS_TestFile()
{
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 1)
        Scr_Error("Usage: fs_testfile(<filename>)", SCRIPTINSTANCE_SERVER);
    char path[260];
    BuildPath(path, sizeof(path), Scr_GetString(0, SCRIPTINSTANCE_SERVER));
    const int h = pCreateFile(path, 0x80000000, 0, 0, 3, 0, 0);
    if (h != -1 && h != 0)
    {
        pCloseHandle(h);
        Scr_AddInt(1, SCRIPTINSTANCE_SERVER);
    }
    else
        Scr_AddInt(0, SCRIPTINSTANCE_SERVER);
}

static void GScr_FS_FOpen()
{
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 2)
        Scr_Error("Usage: fs_fopen(<filename>, <mode>)", SCRIPTINSTANCE_SERVER);
    NG *g = Ng();
    if (!g)
    {
        Scr_AddInt(0, SCRIPTINSTANCE_SERVER);
        return;
    }
    const char *filename = Scr_GetString(0, SCRIPTINSTANCE_SERVER);
    const char *modeStr = Scr_GetString(1, SCRIPTINSTANCE_SERVER);
    int mode; // 0 read, 1 write, 2 append
    if (!NatStrICmp(modeStr, "read"))
        mode = 0;
    else if (!NatStrICmp(modeStr, "write"))
        mode = 1;
    else if (!NatStrICmp(modeStr, "append"))
        mode = 2;
    else
    {
        Scr_Error("fs_fopen: invalid mode. Valid modes are: read, write, append", SCRIPTINSTANCE_SERVER);
        return;
    }
    char path[260];
    BuildPath(path, sizeof(path), filename);
    for (int i = 0; i < MAX_SCRIPT_FILEHANDLES; ++i)
    {
        ScriptFile *f = &g->files[i];
        if (f->h)
            continue;
        memset(f, 0, sizeof(*f));
        if (mode == 0)
        {
            const int h = pCreateFile(path, 0x80000000, 0, 0, 3, 0, 0);
            if (h == -1 || h == 0)
            {
                Scr_AddInt(0, SCRIPTINSTANCE_SERVER);
                return;
            }
            const u32 size = pGetFileSize(h, 0);
            unsigned char *buf = 0;
            u32 got = 0;
            if (size != 0xFFFFFFFFu)
            {
                buf = (unsigned char *)NgAlloc(g, size + 1);
                if (buf && size)
                {
                    if (!pReadFile(h, buf, size, &got, 0))
                        got = 0;
                }
            }
            pCloseHandle(h);
            if (!buf)
            {
                Scr_AddInt(0, SCRIPTINSTANCE_SERVER);
                return;
            }
            buf[got] = 0;
            f->h = 1; // marks the slot used (no engine handle is kept for reads)
            f->mode = 0;
            f->rbuf = buf;
            f->readLen = got;
            f->readPos = 0;
        }
        else
        {
            const int h = pCreateFile(path, 0x40000000, 0, 0, mode == 1 ? 2 : 4, 0x80, 0);
            if (h == -1 || h == 0)
            {
                Scr_AddInt(0, SCRIPTINSTANCE_SERVER);
                return;
            }
            f->h = h;
            f->mode = 1;
            f->writePos = (mode == 2) ? (u64)pGetFileSize(h, 0) : 0;
        }
        for (int k = 0; k < 95 && filename[k]; ++k)
            f->name[k] = filename[k];
        Scr_AddInt(i + 1, SCRIPTINSTANCE_SERVER);
        return;
    }
    Scr_Error("fs_fopen: exceeded maximum open file handles", SCRIPTINSTANCE_SERVER);
}

static void GScr_FS_FClose()
{
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 1)
        Scr_Error("Usage: fs_fclose(<filehandle>)", SCRIPTINSTANCE_SERVER);
    NG *g = Ng();
    if (!g)
        return;
    const int fh = Scr_GetInt(0, SCRIPTINSTANCE_SERVER, 0, -1);
    if (fh < 1 || fh > MAX_SCRIPT_FILEHANDLES)
        Scr_Error("fs_fclose: invalid filehandle", SCRIPTINSTANCE_SERVER);
    ScriptFile *f = &g->files[fh - 1];
    if (f->h && f->mode == 1)
        pCloseHandle(f->h);
    memset(f, 0, sizeof(*f));
}

static void GScr_FS_ReadLine()
{
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 1)
        Scr_Error("Usage: fs_readline(<filehandle>)", SCRIPTINSTANCE_SERVER);
    NG *g = Ng();
    if (!g)
    {
        Scr_AddUndefined(SCRIPTINSTANCE_SERVER);
        return;
    }
    ScriptFile *f = FileFromArg(g, "fs_readline", 0);
    if (f->mode != 0 || f->readPos >= f->readLen)
    {
        Scr_AddUndefined(SCRIPTINSTANCE_SERVER);
        return;
    }
    char line[SCRIPT_LINE_MAX];
    int n = 0;
    while (f->readPos < f->readLen)
    {
        const char c = (char)f->rbuf[f->readPos++];
        if (c == '\n')
            break;
        if (c != '\r' && n < SCRIPT_LINE_MAX - 1)
            line[n++] = c;
    }
    line[n] = 0;
    Scr_AddString(line, SCRIPTINSTANCE_SERVER);
}

static void GScr_FS_WriteLine()
{
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 2)
        Scr_Error("Usage: fs_writeline(<filehandle>, <data>)", SCRIPTINSTANCE_SERVER);
    NG *g = Ng();
    if (!g)
    {
        Scr_AddInt(0, SCRIPTINSTANCE_SERVER);
        return;
    }
    ScriptFile *f = FileFromArg(g, "fs_writeline", 1);
    const char *data = Scr_GetString(1, SCRIPTINSTANCE_SERVER);
    if (f->mode != 1)
    {
        Scr_AddInt(0, SCRIPTINSTANCE_SERVER);
        return;
    }
    // data + "\n", written in pieces of at most 1 KB
    int ok = 1;
    const int len = (int)strlen(data);
    for (int pos = 0; pos <= len && ok;)
    {
        char chunk[1024];
        int n = 0;
        while (n < (int)sizeof(chunk) && pos <= len)
        {
            chunk[n++] = (pos < len) ? data[pos] : '\n';
            ++pos;
        }
        u32 iosb[2] = {0, 0};
        const int st = pNtWriteFile(f->h, 0, 0, 0, iosb, chunk, (u32)n, &f->writePos);
        if (st < 0 || iosb[1] != (u32)n)
            ok = 0;
        else
            f->writePos += (u32)n;
    }
    Scr_AddInt(ok, SCRIPTINSTANCE_SERVER);
}

static void GScr_CmdExec()
{
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 1)
        Scr_Error("Usage: cmdexec(<string>)", SCRIPTINSTANCE_SERVER);
    Cbuf_AddText(0, Scr_GetString(0, SCRIPTINSTANCE_SERVER));
}

struct NamedFn
{
    const char *name;
    BuiltinFunction handler;
};
static const NamedFn GSC_FUNCTIONS[] = {
    {"fs_testfile", GScr_FS_TestFile}, {"fs_fopen", GScr_FS_FOpen},         {"fs_fclose", GScr_FS_FClose},
    {"fs_readline", GScr_FS_ReadLine}, {"fs_writeline", GScr_FS_WriteLine}, {"cmdexec", GScr_CmdExec},
    {0, 0}};

extern "C" BuiltinFunction hook_Scr_GetFunction(const char **pName, int *type)
{
    typedef BuiltinFunction (*Fn)(const char **, int *);
    if (pName && *pName)
    {
        for (const NamedFn *f = GSC_FUNCTIONS; f->name; ++f)
            if (!NatStrICmp(*pName, f->name))
                return f->handler;
    }
    return ORIG(Scr_GetFunction, Fn)(pName, type);
}

// ---- player methods ------------------------------------------------------------------------------------------------------
static gentity_s *PlayerEnt(scr_entref_t entref)
{
    if (entref.classnum != 0)
        Scr_ObjectError("not an entity", SCRIPTINSTANCE_SERVER);
    if (entref.entnum >= T4_MAX_CLIENTS)
        Scr_ObjectError("entity index is out of range", SCRIPTINSTANCE_SERVER);
    gentity_s *ent = &g_entities[entref.entnum];
    if (!ent->client)
        Scr_ObjectError(va("entity %i is not a player", entref.entnum), SCRIPTINSTANCE_SERVER);
    return ent;
}

static void PlayerCmd_SprintButtonPressed(scr_entref_t entref)
{
    gentity_s *ent = PlayerEnt(entref);
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
        Scr_Error("Usage: <client> SprintButtonPressed()\n", SCRIPTINSTANCE_SERVER);
    Scr_AddInt(((ent->client->buttonsSinceLastFrame | ent->client->buttons) & KEY_SPRINT) != 0, SCRIPTINSTANCE_SERVER);
}

static void PlayerCmd_JumpButtonPressed(scr_entref_t entref)
{
    gentity_s *ent = PlayerEnt(entref);
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
        Scr_Error("Usage: <client> JumpButtonPressed()\n", SCRIPTINSTANCE_SERVER);
    Scr_AddInt(((ent->client->buttonsSinceLastFrame | ent->client->buttons) & KEY_GOSTAND) != 0, SCRIPTINSTANCE_SERVER);
}

static void PlayerCmd_SetVelocity(scr_entref_t entref)
{
    float velocity[3] = {0, 0, 0};
    gentity_s *ent = PlayerEnt(entref);
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 1)
        Scr_Error("Usage: <client> SetVelocity( vec3 )\n", SCRIPTINSTANCE_SERVER);
    Scr_GetVector(0, velocity, SCRIPTINSTANCE_SERVER, -1);
    ent->client->ps.velocity[0] = velocity[0];
    ent->client->ps.velocity[1] = velocity[1];
    ent->client->ps.velocity[2] = velocity[2];
}

static void PlayerCmd_GetForwardMove(scr_entref_t entref)
{
    PlayerEnt(entref);
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 0)
        Scr_Error("Usage: <client> GetForwardMove()\n", SCRIPTINSTANCE_SERVER);
    Scr_AddInt(svsHeader->clients[entref.entnum].lastUsercmd.forwardmove, SCRIPTINSTANCE_SERVER);
}

static void PlayerCmd_GetRightMove(scr_entref_t entref)
{
    PlayerEnt(entref);
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 0)
        Scr_Error("Usage: <client> GetRightMove()\n", SCRIPTINSTANCE_SERVER);
    Scr_AddInt(svsHeader->clients[entref.entnum].lastUsercmd.rightmove, SCRIPTINSTANCE_SERVER);
}

// -- bot control from script (botaction / botstop / botmovement / botmeleeparams / botangles / isbot / ishost)
static int ClampMove(int v)
{
    return v < -127 ? -127 : (v > 127 ? 127 : v);
}
static unsigned char ClampByte(int v)
{
    return (unsigned char)(v < 0 ? 0 : (v > 255 ? 255 : v));
}

struct BotActionDef
{
    const char *action;
    int key;
};
static const BotActionDef BOT_ACTIONS[] = {
    {"gostand", KEY_GOSTAND},         {"gocrouch", KEY_CROUCH},         {"goprone", KEY_PRONE},
    {"fire", KEY_FIRE},               {"attack", KEY_FIRE},             {"melee", KEY_MELEE},
    {"frag", KEY_FRAG},               {"smoke", KEY_SMOKE},             {"reload", KEY_RELOAD},
    {"sprint", KEY_SPRINT},           {"leanleft", KEY_LEANLEFT},       {"leanright", KEY_LEANRIGHT},
    {"ads", KEY_ADSMODE | KEY_ADS},   {"speed_throw", KEY_ADSMODE | KEY_ADS}, {"holdbreath", KEY_HOLDBREATH},
    {"activate", KEY_USE},            {"use", KEY_USE},                 {"crouch", KEY_CROUCH},
    {"prone", KEY_PRONE}};

static BotMove *BotSlot(scr_entref_t entref)
{
    PlayerEnt(entref);
    NG *g = Ng();
    if (!g)
        Scr_Error("native state unavailable", SCRIPTINSTANCE_SERVER);
    return &g->botai[entref.entnum];
}

static void PlayerCmd_BotAction(scr_entref_t entref)
{
    BotMove *b = BotSlot(entref);
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 1)
        Scr_Error("Usage: <bot> botAction(<action>);", SCRIPTINSTANCE_SERVER);
    const char *action = Scr_GetString(0, SCRIPTINSTANCE_SERVER);
    if (action[0] != '+' && action[0] != '-')
        Scr_ParamError(0, "Sign for bot action must be '+' or '-'.", SCRIPTINSTANCE_SERVER);
    for (size_t i = 0; i < sizeof(BOT_ACTIONS) / sizeof(BOT_ACTIONS[0]); ++i)
    {
        if (!NatStrICmp(&action[1], BOT_ACTIONS[i].action))
        {
            if (action[0] == '+')
                b->buttons |= BOT_ACTIONS[i].key;
            else
                b->buttons &= ~BOT_ACTIONS[i].key;
            return;
        }
    }
    Scr_ParamError(0, "Unknown bot action.", SCRIPTINSTANCE_SERVER);
}

static void PlayerCmd_BotStop(scr_entref_t entref)
{
    BotMove *b = BotSlot(entref);
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 0)
        Scr_Error("Usage: <bot> botStop();", SCRIPTINSTANCE_SERVER);
    b->buttons = 0;
    b->has_move = false;
    b->melee_charge_yaw = 0.0f;
    b->melee_charge_dist = 0;
}

static void PlayerCmd_BotMovement(scr_entref_t entref)
{
    BotMove *b = BotSlot(entref);
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 2)
        Scr_Error("Usage: <bot> botMovement(<forward>, <right>);", SCRIPTINSTANCE_SERVER);
    b->forwardmove = (char)ClampMove(Scr_GetInt(0, SCRIPTINSTANCE_SERVER, 0, -1));
    b->rightmove = (char)ClampMove(Scr_GetInt(1, SCRIPTINSTANCE_SERVER, 0, -1));
    b->has_move = true;
}

static void PlayerCmd_BotMeleeParams(scr_entref_t entref)
{
    BotMove *b = BotSlot(entref);
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 2)
        Scr_Error("Usage: <bot> botMeleeParams(<yaw>, <dist>);", SCRIPTINSTANCE_SERVER);
    b->melee_charge_yaw = Scr_GetFloat(0, SCRIPTINSTANCE_SERVER);
    b->melee_charge_dist = ClampByte(Scr_GetInt(1, SCRIPTINSTANCE_SERVER, 0, -1));
}

static void PlayerCmd_BotAngles(scr_entref_t entref)
{
    BotMove *b = BotSlot(entref);
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 1)
        Scr_Error("Usage: <bot> botAngles(<angles>);", SCRIPTINSTANCE_SERVER);
    float angles[3] = {0, 0, 0};
    Scr_GetVector(0, angles, SCRIPTINSTANCE_SERVER, -1);
    b->angles[0] = angles[0];
    b->angles[1] = angles[1];
    b->angles[2] = angles[2];
    b->has_angles = true;
}

static void PlayerCmd_IsBot(scr_entref_t entref)
{
    PlayerEnt(entref);
    Scr_AddInt(SV_IsClientBot(entref.entnum), SCRIPTINSTANCE_SERVER);
}

// <bot> botSetAttacker(<attacker>) - BO1 SetAttacker (0x82365BD8), called from the player damage callback.
// Does nothing for non-bots, non-player attackers or when the native state is missing.
static void PlayerCmd_BotSetAttacker(scr_entref_t entref)
{
    PlayerEnt(entref);
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 1)
        Scr_Error("Usage: <bot> botSetAttacker(<attacker>);", SCRIPTINSTANCE_SERVER);
    if (!SV_IsClientBot(entref.entnum) || !Ng())
        return;
    gentity_s *a = Scr_GetEntity(0);
    if (!a || a < g_entities || a >= &g_entities[T4_MAX_CLIENTS])
        return; // players only
    BotBrain_SetAttacker((int)entref.entnum, a);
}

// <bot> botSetScriptEnemy(<entity>) - BO1 SetScriptEnemy (0x822C5280): fight this entity (a dog, a turret).
// Does nothing for non-bots, a missing entity, or one that is not in use / has no health.
static void PlayerCmd_BotSetScriptEnemy(scr_entref_t entref)
{
    PlayerEnt(entref);
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 1)
        Scr_Error("Usage: <bot> botSetScriptEnemy(<entity>);", SCRIPTINSTANCE_SERVER);
    if (!SV_IsClientBot(entref.entnum) || !Ng())
        return;
    gentity_s *e = Scr_GetEntity(0);
    BotBrain_SetScriptEnemy((int)entref.entnum, e);
}

// <bot> botClearScriptEnemy() - BO1 ClearScriptEnemy (0x822C5370)
static void PlayerCmd_BotClearScriptEnemy(scr_entref_t entref)
{
    PlayerEnt(entref);
    if (SV_IsClientBot(entref.entnum) && Ng())
        BotBrain_ClearScriptEnemy((int)entref.entnum);
}

// <bot> botSetScriptGoal(<origin>, <radius>) - BO1 SetScriptGoal (0x822C5090). Does nothing for non-bots.
static void PlayerCmd_BotSetScriptGoal(scr_entref_t entref)
{
    PlayerEnt(entref);
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) != 2)
        Scr_Error("Usage: <bot> botSetScriptGoal(<origin>, <radius>);", SCRIPTINSTANCE_SERVER);
    float origin[3] = {0, 0, 0};
    Scr_GetVector(0, origin, SCRIPTINSTANCE_SERVER, -1);
    const float radius = Scr_GetFloat(1, SCRIPTINSTANCE_SERVER);
    if (SV_IsClientBot(entref.entnum) && Ng())
        BotBrain_SetScriptGoal((int)entref.entnum, origin, radius);
}

// <bot> botClearScriptGoal() - BO1 ClearScriptGoal (0x822C5198)
static void PlayerCmd_BotClearScriptGoal(scr_entref_t entref)
{
    PlayerEnt(entref);
    if (SV_IsClientBot(entref.entnum) && Ng())
        BotBrain_ClearScriptGoal((int)entref.entnum);
}

// <bot> botEnemyNum() - entity number of the bot's current enemy, -1 if none (for the log)
static void PlayerCmd_BotEnemyNum(scr_entref_t entref)
{
    PlayerEnt(entref);
    Scr_AddInt((SV_IsClientBot(entref.entnum) && Ng()) ? BotBrain_EnemyNum((int)entref.entnum) : -1,
               SCRIPTINSTANCE_SERVER);
}

// <bot> botEnemyVisible() - 1 when that enemy is in sight (for the log)
static void PlayerCmd_BotEnemyVisible(scr_entref_t entref)
{
    PlayerEnt(entref);
    Scr_AddInt((SV_IsClientBot(entref.entnum) && Ng()) ? BotBrain_EnemyVisible((int)entref.entnum) : 0,
               SCRIPTINSTANCE_SERVER);
}

static void PlayerCmd_IsHost(scr_entref_t entref)
{
    PlayerEnt(entref);
    Scr_AddInt(entref.entnum == 0 && !SV_IsClientBot(entref.entnum), SCRIPTINSTANCE_SERVER);
}

struct NamedMethod
{
    const char *name;
    BuiltinMethod handler;
};
static const NamedMethod PLAYER_METHODS[] = {{"sprintbuttonpressed", PlayerCmd_SprintButtonPressed},
                                             {"jumpbuttonpressed", PlayerCmd_JumpButtonPressed},
                                             {"setvelocity", PlayerCmd_SetVelocity},
                                             {"getforwardmove", PlayerCmd_GetForwardMove},
                                             {"getrightmove", PlayerCmd_GetRightMove},
                                             {"botaction", PlayerCmd_BotAction},
                                             {"botstop", PlayerCmd_BotStop},
                                             {"botmovement", PlayerCmd_BotMovement},
                                             {"botmeleeparams", PlayerCmd_BotMeleeParams},
                                             {"botangles", PlayerCmd_BotAngles},
                                             {"isbot", PlayerCmd_IsBot},
                                             {"ishost", PlayerCmd_IsHost},
                                             {"botsetattacker", PlayerCmd_BotSetAttacker},
                                             {"botsetscriptgoal", PlayerCmd_BotSetScriptGoal},
                                             {"botsetscriptenemy", PlayerCmd_BotSetScriptEnemy},
                                             {"botclearscriptenemy", PlayerCmd_BotClearScriptEnemy},
                                             {"botclearscriptgoal", PlayerCmd_BotClearScriptGoal},
                                             {"botenemynum", PlayerCmd_BotEnemyNum},
                                             {"botenemyvisible", PlayerCmd_BotEnemyVisible},
                                             {0, 0}};

extern "C" BuiltinMethod hook_Player_GetMethod(const char **pName)
{
    typedef BuiltinMethod (*Fn)(const char **);
    if (pName && *pName)
    {
        for (const NamedMethod *m = PLAYER_METHODS; m->name; ++m)
            if (!NatStrICmp(*pName, m->name))
                return m->handler;
    }
    return ORIG(Player_GetMethod, Fn)(pName);
}

// ---- VM shutdown --------------------------------------------------------------------------------------------------------
void NatBotsReset(NG *g);

extern "C" void *hook_Scr_ShutdownSystem(scriptInstance_t inst, int sys, int bComplete)
{
    typedef void *(*Fn)(scriptInstance_t, int, int);
    NG *g = Ng();
    if (g)
    {
        ScrFilesCloseAll(g);
        g->arenaUsed = 0;
        memset(g->botai, 0, sizeof(g->botai));
        NatBotsReset(g);
    }
    return ORIG(Scr_ShutdownSystem, Fn)(inst, sys, bComplete);
}
