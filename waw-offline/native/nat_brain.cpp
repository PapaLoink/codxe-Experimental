#include "nat.h"
#include "nat_math.h"

// Port of the Black Ops (T5) engine bot AI to World at War MP TU7.
// Every function names its Black Ops original (BO1 MP default_mp.xex, disc version).
// Differences from Black Ops are marked "PORT:".

namespace t4
{
namespace mp
{

// ---------------------------------------------------------------- WaW engine (TU7) -------------------------
static auto Path_Begin = reinterpret_cast<void (*)(void *path)>(0x8235E1F8);
static auto Path_Clear = reinterpret_cast<void (*)(void *path)>(0x8235E240);
static auto Path_FindPath =
    reinterpret_cast<int (*)(void *path, int team, const float *start, const float *goal, int allowNegotiation)>(
        0x8235FA70);
static auto Path_UpdateLookahead =
    reinterpret_cast<void (*)(void *path, const float *pos, int a3, int a4, int a5, int a6)>(0x823602E8);
static auto G_SightTrace =
    reinterpret_cast<void (*)(int *hitNum, const float *start, const float *end, int passEntityNum, int mask)>(
        0x82220660);
static auto SV_FX_GetVisibility = reinterpret_cast<float (*)(const float *start, const float *end)>(0x82284A70);
// SV_SightTrace(hitNum in/out, start, end, passEntityNum0, passEntityNum1, contentmask, 0, 0) - G_SightTrace passes 0x3FF as #1
static auto SV_SightTrace = reinterpret_cast<void (*)(int *hitNum, const float *start, const float *end, int pass0,
                                                      int pass1, int mask, int a7, int a8)>(0x82291F58);

// BO1 0x82365018 / 0x82364B38: visible = trace (ignoring shooter AND target) hits nothing AND smoke visibility >= 0.2
static bool SightClear(const float *eye, const float *end, int self, int target)
{
    int hit = 0;
    SV_SightTrace(&hit, eye, end, self, target, 0x02809803, 0, 0);
    if (hit)
        return false;
    return SV_FX_GetVisibility(eye, end) >= 0.2f;
}
static auto G_random = reinterpret_cast<float (*)()>(0x822B50C8);
static auto BG_ClipForWeapon = reinterpret_cast<int (*)(int weapon)>(0x82141B30);
static auto Dvar_RegisterFloat = reinterpret_cast<dvar_s *(*)(const char *name, float value, float min, float max,
                                                              DvarFlags flags, const char *desc)>(0x822BF240);
static char **const bg_weaponDefs = reinterpret_cast<char **>(0x824C6CF8);
static char **const pathDataPtr = reinterpret_cast<char **>(0x824914F0); // +4 node count, +8 nodes (0x80 each)

// path_t (0x3E4 bytes, same field positions as Black Ops)
#define PATH_SIZE 0x3E4
#define PATH_LEN(p) (*reinterpret_cast<short *>((p) + 0x380))
#define PATH_GOAL(p) (reinterpret_cast<float *>((p) + 0x0))
#define PATH_LOOKDIR(p) (reinterpret_cast<float *>((p) + 0x398))
#define PATH_REMAIN(p) (*reinterpret_cast<float *>((p) + 0x3AC))

// playerState / gclient positions (codxe structs.h + WaW script handlers)
#define PS_I(ps, o) (*reinterpret_cast<int *>(reinterpret_cast<char *>(ps) + (o)))
#define PS_F(ps, o) (*reinterpret_cast<float *>(reinterpret_cast<char *>(ps) + (o)))
#define PS_V(ps, o) (reinterpret_cast<float *>(reinterpret_cast<char *>(ps) + (o)))
#define PS_ORIGIN 0x20
#define PS_VELOCITY 0x2C
#define PS_DELTA 0x7C
#define PS_EFLAGS 0xCC
#define PS_WEAPON 0x104
#define PS_WEAPONSTATE 0x108
#define PS_ADSFRAC 0x110
#define PS_VIEWANGLES 0x124
#define PS_VIEWHEIGHT 0x134
#define PS_AMMOCLIP 0xA78 // int[], index BG_ClipForWeapon(w)
#define GC_SESSIONSTATE 0x39AC
#define GC_TEAM 0x3A80
#define CL_LASTCMD 0x20EF4

// WeaponDef (OpenAssetTools T4 layout, iClipSize checked in WaW code)
#define WD_I(wd, o) (*reinterpret_cast<int *>((wd) + (o)))
#define WD_F(wd, o) (*reinterpret_cast<float *>((wd) + (o)))
#define WD_WEAPTYPE 0x144
#define WD_FIRETYPE 0x158
#define WD_CLIPSIZE 0x408
#define WD_LOWAMMO 0x6C0
#define WD_FIGHTDIST 0x878
#define WD_MAXDIST 0x87C

// Black Ops button -> WaW key
#define B_ATTACK KEY_FIRE
#define B_SPRINT KEY_SPRINT
#define B_MELEE KEY_MELEE
#define B_RELOAD KEY_RELOAD
#define B_CROUCH KEY_CROUCH
#define B_PRONE KEY_PRONE
#define B_ADS (KEY_ADSMODE | KEY_ADS)
#define B_FRAG KEY_FRAG
#define B_SMOKE KEY_SMOKE

// ---------------------------------------------------------------- bot memory (BO1 0x44C per client) --------
enum
{
    BF_NEWENEMY = 1,
    BF_ROAMING = 2,
    BF_SCRIPTGOAL = 4, // BO1 flag 4
    BF_KEEPENEMY = 8, // BO1 flag 8, set by SetScriptEnemy
    BF_BIGTURN = 0x10,
    BF_SPOTTED = 0x20,
    BF_STRAFING = 0x40
};

struct BotState
{
    __declspec(align(16)) char path[0x3F0]; // BO1 bot+0x000 (engine path_t)
    gentity_s *enemy;                       // +0x3E8
    float enemyDot;                         // +0x3EC
    float enemyDistSq;                      // +0x3F0
    int acquiredTime;                       // +0x3F4 (also burst timer)
    int lastSeenTime;                       // +0x3F8
    int reactionEnd;                        // +0x3FC
    int forgetTime;                         // +0x400
    int strafeEnd;                          // +0x404
    float lastKnownPos[3];                  // +0x408
    int enemyHidden;                        // +0x418 (0 = in sight)
    int adsEnd;                             // +0x420
    int pitchHoldEnd;                       // +0x424
    int crouchEnd;                          // +0x428
    int nextFireTime;                       // +0x430
    float heldPitch;                        // +0x434
    int flags;                              // +0x448
    int pathStartTime;                      // +0x3C0
    float cachedFov, fovCos;                // bot globals 0x83437DE0
    gentity_s *attacker;                    // +0x41C, set by the script method botSetAttacker (BO1 SetAttacker 0x82365BD8)
    int damaged;                            // hit since the last think (stands in for BO1's per-frame ps damage field +0x1C0)
    float scriptGoal[3];                    // +0x438
    float scriptGoalRadius;                 // +0x444
    int wantWeapon;                         // weapon asked for by script switchtoweapon (BO1 forced weapon +0x414)
    int wantUntil;                          // give up after this time
    gentity_s *flankFor;                    // spread rule (not in BO1): enemy this flank spot was picked for
    float flank[3];                         // spread rule: the other way to walk
    int flankUntil;                         // spread rule: walk to the flank spot until this time
    int flankCool;                          // spread rule: no new flank before this time
    gentity_s *seenFor;                     // last-seen chase (not in BO1): this bot has seen this enemy, lastKnownPos is valid
    gentity_s *huntDoneFor;                 // last-seen chase: reached the last seen spot of this enemy, stop chasing it unseen
};

struct Threat // BO1 0x2C-byte candidate, first 4 fields
{
    gentity_s *ent;
    float dot;
    float distSq;
    int time;
};

// Route usage penalty (MW2 Bot Warfare AStarSearch / level.waypointusage idea; not in Black Ops)
#define USE_MAXTEAMMATES 2 // teammates whose routes count (the next two client numbers with a path), so at most x4

struct BrainG
{
    dvar_s *f_sv_botBrain;
    dvar_s *f_sv_botFov;
    dvar_s *f_sv_botGoalRadius;
    dvar_s *f_sv_botCloseDistance;
    dvar_s *f_sv_botSprintDistance;
    dvar_s *f_sv_botCrouchDistance;
    dvar_s *f_sv_botTargetLeadBias;
    dvar_s *f_sv_botMinAdsTime;
    dvar_s *f_sv_botMaxAdsTime;
    dvar_s *f_sv_botMinPitchTime;
    dvar_s *f_sv_botMaxPitchTime;
    dvar_s *f_sv_botMinCrouchTime;
    dvar_s *f_sv_botMaxCrouchTime;
    dvar_s *f_sv_botMinDeathTime;
    dvar_s *f_sv_botMaxDeathTime;
    dvar_s *f_sv_botMinFireTime;
    dvar_s *f_sv_botMaxFireTime;
    dvar_s *f_sv_botMinReactionTime;
    dvar_s *f_sv_botMaxReactionTime;
    dvar_s *f_sv_botYawSpeed;
    dvar_s *f_sv_botYawSpeedAds;
    dvar_s *f_sv_botPitchUp;
    dvar_s *f_sv_botPitchDown;
    dvar_s *f_sv_botPitchSpeed;
    dvar_s *f_sv_botPitchSpeedAds;
    dvar_s *f_sv_botStrafeChance;
    dvar_s *f_sv_botMinStrafeTime;
    dvar_s *f_sv_botMaxStrafeTime;
    bool dvarsOk;
    BotState bots[T4_MAX_CLIENTS];
};
static_assert(sizeof(BrainG) <= BRAIN_BYTES, "BRAIN_BYTES too small");
#define g_bots (BG->bots)


// ---------------------------------------------------------------- settings (Black Ops names / defaults) ---
// (dvar pointers live in the NG block, see BrainG)
#define BG ((BrainG *)(NG_BASE + (u32)offsetof(NG, brain)))
#define sv_botBrain (BG->f_sv_botBrain)
#define sv_botFov (BG->f_sv_botFov)
#define sv_botGoalRadius (BG->f_sv_botGoalRadius)
#define sv_botCloseDistance (BG->f_sv_botCloseDistance)
#define sv_botSprintDistance (BG->f_sv_botSprintDistance)
#define sv_botCrouchDistance (BG->f_sv_botCrouchDistance)
#define sv_botTargetLeadBias (BG->f_sv_botTargetLeadBias)
#define sv_botMinAdsTime (BG->f_sv_botMinAdsTime)
#define sv_botMaxAdsTime (BG->f_sv_botMaxAdsTime)
#define sv_botMinPitchTime (BG->f_sv_botMinPitchTime)
#define sv_botMaxPitchTime (BG->f_sv_botMaxPitchTime)
#define sv_botMinCrouchTime (BG->f_sv_botMinCrouchTime)
#define sv_botMaxCrouchTime (BG->f_sv_botMaxCrouchTime)
#define sv_botMinDeathTime (BG->f_sv_botMinDeathTime)
#define sv_botMaxDeathTime (BG->f_sv_botMaxDeathTime)
#define sv_botMinFireTime (BG->f_sv_botMinFireTime)
#define sv_botMaxFireTime (BG->f_sv_botMaxFireTime)
#define sv_botMinReactionTime (BG->f_sv_botMinReactionTime)
#define sv_botMaxReactionTime (BG->f_sv_botMaxReactionTime)
#define sv_botYawSpeed (BG->f_sv_botYawSpeed)
#define sv_botYawSpeedAds (BG->f_sv_botYawSpeedAds)
#define sv_botPitchUp (BG->f_sv_botPitchUp)
#define sv_botPitchDown (BG->f_sv_botPitchDown)
#define sv_botPitchSpeed (BG->f_sv_botPitchSpeed)
#define sv_botPitchSpeedAds (BG->f_sv_botPitchSpeedAds)
#define sv_botStrafeChance (BG->f_sv_botStrafeChance)
#define sv_botMinStrafeTime (BG->f_sv_botMinStrafeTime)
#define sv_botMaxStrafeTime (BG->f_sv_botMaxStrafeTime)

#define DV(d) ((d)->current.value)
#define DVI(d) ((int)((d)->current.value))

#define g_dvarsOk (BG->dvarsOk)

// Register and check the result: right name and float type. Anything else (an engine dvar that took the slot,
// or a text dvar a script created first) is not trusted: the brain stays off instead of reading the wrong setting.
static dvar_s *RegF(const char *n, float v, float mn, float mx, const char *desc)
{
    dvar_s *d = Dvar_RegisterFloat(n, v, mn, mx, DVAR_FLAG_NONE, desc);
    if (!d || !d->name || strcmp(d->name, n) != 0 || d->type != DVAR_TYPE_FLOAT)
    {
        g_dvarsOk = false;
        return 0;
    }
    return d;
}

void BotBrain_RegisterDvars()
{
    if (sv_botFov && g_dvarsOk)
        return;
    g_dvarsOk = true; // RegF clears it on the first bad result
    sv_botBrain = RegF("sv_botBrain", 1, 0, 1, "1 = test clients use the Black Ops engine bot AI");
    // BO1 0x82365C40 - same names, defaults and limits
    sv_botFov = RegF("sv_botFov", 65, 1, 160, "Bot field of view angle in degrees");
    sv_botGoalRadius = RegF("sv_botGoalRadius", 128, 0, 4096, "Bot goal radius");
    sv_botCloseDistance = RegF("sv_botCloseDistance", 256, 0, 4096, "Bot enemy close distance");
    sv_botSprintDistance = RegF("sv_botSprintDistance", 512, 1, 4096, "Bot sprint distance");
    sv_botCrouchDistance = RegF("sv_botCrouchDistance", 32, 1, 4096, "Bot crouch distance");
    sv_botTargetLeadBias = RegF("sv_botTargetLeadBias", 4, 0, 25, "Bot target lead bias");
    sv_botMinAdsTime = RegF("sv_botMinAdsTime", 1000, 0, 10000, "");
    sv_botMaxAdsTime = RegF("sv_botMaxAdsTime", 1500, 0, 10000, "");
    sv_botMinPitchTime = RegF("sv_botMinPitchTime", 500, 0, 10000, "");
    sv_botMaxPitchTime = RegF("sv_botMaxPitchTime", 1000, 0, 10000, "");
    sv_botMinCrouchTime = RegF("sv_botMinCrouchTime", 2000, 0, 10000, "");
    sv_botMaxCrouchTime = RegF("sv_botMaxCrouchTime", 4000, 0, 10000, "");
    sv_botMinDeathTime = RegF("sv_botMinDeathTime", 500, 0, 10000, "");
    sv_botMaxDeathTime = RegF("sv_botMaxDeathTime", 1000, 0, 10000, "");
    sv_botMinFireTime = RegF("sv_botMinFireTime", 400, 0, 2000, "");
    sv_botMaxFireTime = RegF("sv_botMaxFireTime", 600, 0, 2000, "");
    sv_botMinReactionTime = RegF("sv_botMinReactionTime", 500, 0, 5000, "");
    sv_botMaxReactionTime = RegF("sv_botMaxReactionTime", 1000, 0, 5000, "");
    sv_botYawSpeed = RegF("sv_botYawSpeed", 4, 0, 100, "Bot yaw rate for normal turning");
    sv_botYawSpeedAds = RegF("sv_botYawSpeedAds", 5, 0, 100, "");
    sv_botPitchUp = RegF("sv_botPitchUp", -10, -90, 0, "");
    sv_botPitchDown = RegF("sv_botPitchDown", 20, 0, 90, "");
    sv_botPitchSpeed = RegF("sv_botPitchSpeed", 2, 0, 100, "");
    sv_botPitchSpeedAds = RegF("sv_botPitchSpeedAds", 5, 0, 100, "");
    sv_botStrafeChance = RegF("sv_botStrafeChance", 0.1f, 0, 1, "");
    sv_botMinStrafeTime = RegF("sv_botMinStrafeTime", 3000, 0, 10000, "");
    sv_botMaxStrafeTime = RegF("sv_botMaxStrafeTime", 6000, 0, 10000, "");
}

bool BotBrain_Enabled()
{
    if (!g_dvarsOk || !sv_botFov || !sv_botBrain)
        BotBrain_RegisterDvars();
    // only trust the settings if every one of them is the real float dvar (checked by name and type in RegF)
    return g_dvarsOk && sv_botBrain && sv_botBrain->current.value > 0.5f;
}

static bool AttackerValid(gentity_s *self, gentity_s *a);

// called by the script method botSetAttacker from the player damage callback (BO1 _bot.gsc bot_damage_callback)
void BotBrain_SetAttacker(int clientNum, gentity_s *attacker)
{
    if (clientNum < 0 || clientNum >= T4_MAX_CLIENTS)
        return;
    BotState *b = &g_bots[clientNum];
    gentity_s *self = &g_entities[clientNum];
    b->attacker = (self->client && AttackerValid(self, attacker)) ? attacker : NULL;
    b->damaged = 1;
}

static void ClearEnemy(BotState *b);
static int LevelTime();

// BO1 SetScriptEnemy (0x82365AC0): needs an entity that is in use with health > 0; the bot takes it as its enemy,
// flag 8 keeps it until it dies or is forgotten. PORT: in use = linked, entity slot below 1022 (BO1 refuses 0x3FE/0x3FF).
void BotBrain_SetScriptEnemy(int clientNum, gentity_s *ent)
{
    if (clientNum < 0 || clientNum >= T4_MAX_CLIENTS || !ent)
        return;
    if (ent < g_entities || ent >= &g_entities[1022] || ent == &g_entities[clientNum])
        return;
    if (!ent->r.linked || ent->health <= 0)
        return;
    BotState *b = &g_bots[clientNum];
    b->enemy = ent;
    b->flags |= BF_KEEPENEMY;
    b->acquiredTime = LevelTime();
}

// BO1 ClearScriptEnemy (0x82365B20): drop the enemy and the path, hidden = -1
void BotBrain_ClearScriptEnemy(int clientNum)
{
    if (clientNum < 0 || clientNum >= T4_MAX_CLIENTS)
        return;
    BotState *b = &g_bots[clientNum];
    ClearEnemy(b);
    Path_Clear(b->path);
    b->enemyHidden = -1;
}

// ---- script interface ------------------------------------------------------------------------------------
// BO1 SetScriptGoal helper 0x82365A48: store origin + radius, set flag 4
void BotBrain_SetScriptGoal(int clientNum, const float *origin, float radius)
{
    if (clientNum < 0 || clientNum >= T4_MAX_CLIENTS)
        return;
    BotState *b = &g_bots[clientNum];
    b->scriptGoal[0] = origin[0], b->scriptGoal[1] = origin[1], b->scriptGoal[2] = origin[2];
    b->scriptGoalRadius = radius;
    b->flags |= BF_SCRIPTGOAL;
}

// BO1 ClearScriptGoal helper 0x82365A90: clear flag 4, drop the path
void BotBrain_ClearScriptGoal(int clientNum)
{
    if (clientNum < 0 || clientNum >= T4_MAX_CLIENTS)
        return;
    BotState *b = &g_bots[clientNum];
    if (!(b->flags & BF_SCRIPTGOAL))
        return;
    b->flags &= ~BF_SCRIPTGOAL;
    Path_Clear(b->path);
}

int BotBrain_EnemyNum(int clientNum)
{
    if (clientNum < 0 || clientNum >= T4_MAX_CLIENTS || !g_bots[clientNum].enemy)
        return -1;
    return (int)(g_bots[clientNum].enemy - g_entities);
}

int BotBrain_EnemyVisible(int clientNum)
{
    if (clientNum < 0 || clientNum >= T4_MAX_CLIENTS || !g_bots[clientNum].enemy)
        return 0;
    return g_bots[clientNum].enemyHidden == 0;
}

// PORT: stands in for BO1's forced weapon (+0x414). Called when the engine selects a weapon for a client
// (script switchtoweapon); the brain asks for it until the player is holding it.
void BotBrain_RequestWeapon(int clientNum, int weapon)
{
    if (clientNum < 0 || clientNum >= T4_MAX_CLIENTS)
        return;
    g_bots[clientNum].wantWeapon = weapon;
    g_bots[clientNum].wantUntil = level->time + 3000;
}

void BotBrain_Reset()
{
    memset(g_bots, 0, sizeof(g_bots));
    // dvars are rebuilt by the engine on map change: drop the cached pointers, re-register lazily (BotBrain_Enabled)
    sv_botFov = 0;
    sv_botBrain = 0;
}

// ---------------------------------------------------------------- small helpers ----------------------------
static int LevelTime()
{
    return level->time;
}
static float Rand01()
{
    return G_random();
}
static int RandInt(int mn, int mx) // BO1 0x823D9FF0 randomint_range [mn, mx)
{
    if (mx <= mn)
        return mn;
    return mn + (int)(Rand01() * (float)(mx - mn));
}
static float RandFloat(float mn, float mx) // BO1 0x823D9FA0
{
    return mn + Rand01() * (mx - mn);
}
static float Dot(const float *a, const float *b)
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
static float DistSq(const float *a, const float *b)
{
    float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return x * x + y * y + z * z;
}
static void Normalize(float *v)
{
    float l = sqrtf(Dot(v, v));
    float s = (l > 0) ? 1.0f / l : 1.0f;
    v[0] *= s, v[1] *= s, v[2] *= s;
}
static void AngleVectors(const float *ang, float *fwd, float *right)
{
    float p = ang[0] * (3.14159265f / 180.0f), y = ang[1] * (3.14159265f / 180.0f), r = ang[2] * (3.14159265f / 180.0f);
    float sp = sinf(p), cp = cosf(p), sy = sinf(y), cy = cosf(y), sr = sinf(r), cr = cosf(r);
    if (fwd)
        fwd[0] = cp * cy, fwd[1] = cp * sy, fwd[2] = -sp;
    if (right)
        right[0] = -sr * sp * cy + cr * sy, right[1] = -sr * sp * sy - cr * cy, right[2] = -sr * cp;
}
static void VecToAngles(const float *v, float *ang) // BO1 vectoangles 0x823D7770
{
    float yaw, pitch;
    if (v[1] == 0 && v[0] == 0)
    {
        yaw = 0;
        pitch = (v[2] > 0) ? 270.0f : 90.0f;
    }
    else
    {
        yaw = atan2f(v[1], v[0]) * (180.0f / 3.14159265f);
        if (yaw < 0)
            yaw += 360;
        float f = sqrtf(v[0] * v[0] + v[1] * v[1]);
        pitch = atan2f(v[2], f) * (180.0f / 3.14159265f);
        if (pitch < 0)
            pitch += 360;
    }
    ang[0] = -pitch;
    ang[1] = yaw;
    ang[2] = 0;
}
static float AngleNormalize180(float a)
{
    a = a - 360.0f * floorf(a / 360.0f + 0.5f);
    return a;
}
static float DiffTrackAngle(float tgt, float cur, float rate, float dt) // BO1 0x823D71E0
{
    float d = AngleNormalize180(tgt - cur);
    float step = d * rate * dt;
    float maxStep = fabsf(d);
    if (fabsf(step) > maxStep)
        step = d;
    return cur + step;
}

static void *PS(gentity_s *e)
{
    return &e->client->ps;
}
static void EyePos(gentity_s *e, float *out)
{
    void *ps = PS(e);
    out[0] = PS_V(ps, PS_ORIGIN)[0];
    out[1] = PS_V(ps, PS_ORIGIN)[1];
    out[2] = PS_V(ps, PS_ORIGIN)[2] + PS_F(ps, PS_VIEWHEIGHT);
}
static const float *Origin(gentity_s *e)
{
    return e->client ? PS_V(PS(e), PS_ORIGIN) : e->r.currentOrigin;
}
static char *WeaponDef(void *ps)
{
    int w = PS_I(ps, PS_WEAPON);
    return (w > 0) ? bg_weaponDefs[w] : NULL;
}
static bool HasAmmoInClip(void *ps)
{
    int w = PS_I(ps, PS_WEAPON);
    if (w <= 0)
        return false;
    return reinterpret_cast<int *>(reinterpret_cast<char *>(ps) + PS_AMMOCLIP)[BG_ClipForWeapon(w)] > 0;
}
static bool PathExists(BotState *b)
{
    return PATH_LEN(b->path) > 0;
}
static bool Alive(gentity_s *e)
{
    return e && e->client && e->health > 0 && *reinterpret_cast<int *>(reinterpret_cast<char *>(e->client) + GC_SESSIONSTATE) == 0;
}
static int Team(gentity_s *e)
{
    return *reinterpret_cast<int *>(reinterpret_cast<char *>(e->client) + GC_TEAM);
}

// BO1 0x82365920 - predicted position, sv_botTargetLeadBias * 50 ms ahead
static void PredictPosition(gentity_s *e, float *out)
{
    const float *o = Origin(e);
    float t = (float)(DVI(sv_botTargetLeadBias) * 50) * 0.001f;
    if (e->client)
    {
        const float *v = PS_V(PS(e), PS_VELOCITY);
        out[0] = o[0] + v[0] * t, out[1] = o[1] + v[1] * t, out[2] = o[2] + v[2] * t;
    }
    else
        out[0] = o[0], out[1] = o[1], out[2] = o[2];
}

// ---------------------------------------------------------------- target choice (Bot_Threat.c) -------------
static void ClearEnemy(BotState *b) // BO1 0x82364D78
{
    b->enemy = NULL;
    b->enemyDot = b->enemyDistSq = 0;
    b->acquiredTime = b->lastSeenTime = b->reactionEnd = b->forgetTime = b->strafeEnd = 0;
    b->lastKnownPos[0] = b->lastKnownPos[1] = b->lastKnownPos[2] = 0;
    b->seenFor = b->huntDoneFor = NULL;
    b->attacker = NULL; // BO1 0x82364D78 clears +0x41C too
    b->flags &= ~(BF_NEWENEMY | BF_KEEPENEMY);
}

// BO1 SetAttacker (0x82365BD8): only entities that can fight back. PORT: player clients only, and in team modes not a
// teammate (BO1 does not check the team here; with friendly fire off a teammate's shot does no damage anyway).
static bool AttackerValid(gentity_s *self, gentity_s *a)
{
    if (!a || a == self || !Alive(a))
        return false;
    const int mine = Team(self), theirs = Team(a);
    if (theirs == 3)
        return false;
    return !(mine && theirs == mine);
}

static bool InFov(BotState *b, gentity_s *self, gentity_s *t, float *dotOut) // BO1 0x823648E0
{
    if (!t)
        return false;
    float dir[3], fwd[3];
    const float *so = Origin(self), *to = Origin(t);
    dir[0] = to[0] - so[0], dir[1] = to[1] - so[1], dir[2] = to[2] - so[2];
    Normalize(dir);
    AngleVectors(PS_V(PS(self), PS_VIEWANGLES), fwd, NULL);
    Normalize(fwd);
    *dotOut = Dot(fwd, dir);
    float lim = (DistSq(to, so) < 55.0f * 55.0f) ? 0.7f : b->fovCos;
    return *dotOut > lim;
}

static bool InWeaponRange(gentity_s *self, gentity_s *t, float *distOut) // BO1 0x82364A60
{
    if (!t)
        return false;
    *distOut = DistSq(Origin(t), Origin(self));
    char *wd = WeaponDef(PS(self));
    if (!wd)
        return true;
    float r = WD_F(wd, WD_MAXDIST);
    return *distOut < r * r;
}

static bool CanSee(BotState *b, gentity_s *self, gentity_s *t, float dot) // BO1 0x82365018
{
    if (dot < b->fovCos)
        return false;
    float eye[3], end[3];
    EyePos(self, eye);
    if (t->client)
        EyePos(t, end);
    else
    {
        const float *o = Origin(t);
        end[0] = o[0], end[1] = o[1], end[2] = o[2] + 15.0f; // same point the aim uses (dog height)
    }
    return SightClear(eye, end, self->s.number, t->s.number); // PORT: WaW sighttracepassed mask
}

static void PickThreat(BotState *b, Threat *cand, int count) // BO1 0x82364DC8
{
    Threat cur = {b->enemy, b->enemyDot, b->enemyDistSq, b->acquiredTime};
    Threat *best = &cur;
    float close2 = DV(sv_botCloseDistance) * DV(sv_botCloseDistance);
    for (int i = 0; i < count; i++)
    {
        Threat *c = &cand[i];
        if (!c->ent)
            continue;
        if (!best->ent)
        {
            best = c;
            break;
        }
        if (best->ent == c->ent)
            continue;
        bool moreInView = (1 - c->dot) < (1 - b->enemyDot);
        bool closer = c->distSq < b->enemyDistSq;
        bool veryClose = c->distSq < close2;
        bool curIsBot = best->ent->client && SV_IsClientBot(best->ent->s.number);
        if (veryClose)
        {
            best = c;
            break;
        }
        if (!best->time || LevelTime() - best->time <= 500)
            continue;
        if (closer && moreInView)
        {
            best = c;
            continue;
        }
        if (curIsBot && Rand01() < 0.75f)
        {
            best = c;
            continue;
        }
        if (closer && Rand01() < 0.5f)
        {
            best = c;
            continue;
        }
        if (moreInView && Rand01() < 0.5f)
        {
            best = c;
            continue;
        }
        best->time = LevelTime();
    }
    if (best != &cur && best->ent)
    {
        b->enemy = best->ent;
        b->enemyDot = best->dot;
        b->enemyDistSq = best->distSq;
        b->acquiredTime = LevelTime();
        b->flags |= BF_NEWENEMY;
    }
    else
    {
        b->acquiredTime = cur.time;
        b->flags &= ~BF_NEWENEMY;
    }
}

static void UpdateThreat(BotState *b, gentity_s *self) // BO1 0x82365178
{
    int myTeam = Team(self);
    if (myTeam == 3)
    {
        ClearEnemy(b);
        return;
    }
    Threat cand[T4_MAX_CLIENTS];
    memset(cand, 0, sizeof(cand));
    const bool damaged = b->damaged != 0; // BO1 reads the per-frame damage field; ours is "hit since the last think"
    b->damaged = 0;

    if (b->enemy && b->enemy->client && !Alive(b->enemy) && b->enemy->health > 0) // enemy left / went spectator (players only: dogs, turrets have no client)
        ClearEnemy(b);
    if (b->enemy && b->enemyHidden &&
        ((!b->lastSeenTime && LevelTime() - b->acquiredTime > 10000) ||
         (b->lastSeenTime && LevelTime() - b->lastSeenTime > 10000)))
        ClearEnemy(b); // forget after 10 s unseen
    if (damaged && b->forgetTime)
        b->forgetTime = LevelTime(); // BO1: getting hit ends the wait after a kill
    if (b->enemy && b->forgetTime && LevelTime() >= b->forgetTime)
        ClearEnemy(b);

    if (b->enemy)
    {
        if (!b->forgetTime && b->enemy->health <= 0)
        { // enemy died: wait sv_botMin/MaxDeathTime
            b->forgetTime = LevelTime() + RandInt(DVI(sv_botMinDeathTime), DVI(sv_botMaxDeathTime));
            return;
        }
        if (b->enemy->health > 0)
        {
            InFov(b, self, b->enemy, &b->enemyDot);
            InWeaponRange(self, b->enemy, &b->enemyDistSq);
        }
    }
    if (b->flags & BF_KEEPENEMY)
        return; // BO1: script enemy is kept until it dies or is forgotten
    if (b->enemy && b->enemy->health > 0 && b->enemyDistSq < DV(sv_botCloseDistance) * DV(sv_botCloseDistance))
        return;
    if (b->enemyHidden && damaged) // BO1 0x82365178: hit while the current enemy is out of sight -> turn on the attacker
    {
        gentity_s *a = b->attacker;
        if (a && a != b->enemy && AttackerValid(self, a))
        {
            b->enemy = a;
            InFov(b, self, a, &b->enemyDot);
            InWeaponRange(self, a, &b->enemyDistSq);
            b->acquiredTime = LevelTime();
            b->flags |= BF_NEWENEMY;
            return;
        }
        b->attacker = NULL;
    }

    int maxc = (*sv_maxclients)->current.integer;
    if (maxc > T4_MAX_CLIENTS)
        maxc = T4_MAX_CLIENTS;
    for (int i = 0; i < maxc; i++)
    {
        gentity_s *o = &g_entities[i];
        if (o == self || !Alive(o))
            continue;
        int t = Team(o);
        if (t == 3 || (myTeam && t == myTeam))
            continue; // FFA when team 0
        Threat *c = &cand[i];
        InFov(b, self, o, &c->dot);
        if (!CanSee(b, self, o, c->dot))
            continue;
        InWeaponRange(self, o, &c->distSq);
        c->ent = o;
    }
    PickThreat(b, cand, maxc);
}

// ---------------------------------------------------------------- line of sight (BO1 0x82364B38) -----------
// lastKnownPos follows an enemy this bot has seen while it is in sight and for 1 s after sight is lost, whatever the reason
// (blocked view or out of the field of view). Without this, an enemy that left the field of view had lastKnownPos 0,0,0.
static void TrackLastKnown(BotState *b, gentity_s *e)
{
    if (b->seenFor == e && b->lastSeenTime && LevelTime() - b->lastSeenTime < 1000)
    {
        const float *o = Origin(e);
        b->lastKnownPos[0] = o[0], b->lastKnownPos[1] = o[1], b->lastKnownPos[2] = o[2];
    }
}

static void UpdateVisibility(BotState *b, gentity_s *self)
{
    gentity_s *e = b->enemy;
    if (!e)
    {
        b->enemyHidden = -1;
        return;
    }
    float lim = (b->enemyDistSq < 55.0f * 55.0f) ? 0.7f : b->fovCos;
    if (b->enemyDot < lim)
    {
        b->enemyHidden = -1;
        TrackLastKnown(b, e);
        return;
    }
    int was = b->enemyHidden;
    float eye[3], tgt[3];
    EyePos(self, eye);
    if (e->client)
        EyePos(e, tgt);
    else
    {
        const float *o = Origin(e);
        tgt[0] = o[0], tgt[1] = o[1], tgt[2] = o[2] + 15.0f;
    }
    b->enemyHidden = SightClear(eye, tgt, self->s.number, e->s.number) ? 0 : -1;
    if (was && !b->enemyHidden)
        b->flags |= BF_SPOTTED;
    else
        b->flags &= ~BF_SPOTTED;
    if (!b->enemyHidden)
    {
        b->lastSeenTime = LevelTime();
        b->seenFor = e;
        b->huntDoneFor = NULL;
        TrackLastKnown(b, e);
    }
    else if (b->lastSeenTime && LevelTime() - b->lastSeenTime < 1000)
    {
        const float *o = Origin(e);
        b->lastKnownPos[0] = o[0], b->lastKnownPos[1] = o[1], b->lastKnownPos[2] = o[2];
    }
}

// ---------------------------------------------------------------- movement (Bot_Move.c) --------------------
static const signed char kWalkFwd[6] = {-64, 64, 127, 127, 127, -127};
static const signed char kWalkRight[9] = {-127, -64, 64, 127, 0, 0, 0, 0, 0};
static const signed char kStrafeFwd[5] = {-64, 64, 0, 0, 0};
static const signed char kStrafeRtHip[4] = {-127, -64, 64, 127};
static const signed char kStrafeRtAds[2] = {-127, 127};

static bool AtGoal(const float *pos, BotState *b, float radius) // BO1 0x82364828
{
    if (radius == 0)
        radius = DV(sv_botGoalRadius);
    if (!PathExists(b))
        return false;
    return DistSq(PATH_GOAL(b->path), pos) < radius * radius;
}

static bool IsMoving(void *ps) // BO1 0x82364678
{
    float fwd[3];
    AngleVectors(PS_V(ps, PS_VIEWANGLES), fwd, NULL);
    return fabsf(Dot(PS_V(ps, PS_VELOCITY), fwd)) > 1.0f;
}

static void PickStrafe(void *ps, usercmd_s *cmd) // BO1 0x82364790
{
    cmd->forwardmove = kStrafeFwd[RandInt(0, 5)];
    cmd->rightmove = (PS_F(ps, PS_ADSFRAC) >= 1.0f) ? kStrafeRtAds[RandInt(0, 2)] : kStrafeRtHip[RandInt(0, 4)];
}

static void Strafe(BotState *b, gentity_s *self, usercmd_s *cmd) // BO1 0x823663F0
{
    void *ps = PS(self);
    if (b->flags & BF_STRAFING)
    { // don't strafe into walls
        float start[3], end[3];
        const float *o = Origin(self);
        PredictPosition(self, end);
        start[0] = o[0], start[1] = o[1], start[2] = o[2] + PS_F(ps, PS_VIEWHEIGHT) * 0.5f;
        end[2] += PS_F(ps, PS_VIEWHEIGHT) * 0.5f;
        int hit = 0;
        G_SightTrace(&hit, start, end, self->s.number, 0x02809803); // PORT: BO1 capsule trace 0x82379700
        if (hit)
            PickStrafe(ps, cmd);
    }
    if (!b->enemyHidden)
    {
        float d2;
        if (!InWeaponRange(self, b->enemy, &d2))
            return;
    }
    if (!b->enemyHidden && ((b->flags & BF_SPOTTED) || LevelTime() >= b->strafeEnd))
    {
        if (Rand01() < DV(sv_botStrafeChance))
        {
            PickStrafe(ps, cmd);
            b->flags |= BF_STRAFING;
        }
        else
        {
            cmd->forwardmove = 0;
            cmd->rightmove = 0;
            b->flags &= ~BF_STRAFING;
        }
        b->strafeEnd = LevelTime() + RandInt(DVI(sv_botMinStrafeTime), DVI(sv_botMaxStrafeTime));
    }
}

static void RandomWalk(BotState *b, usercmd_s *cmd) // BO1 0x823646F8
{
    if (LevelTime() < b->strafeEnd)
        return;
    cmd->forwardmove = kWalkFwd[RandInt(0, 6)];
    cmd->rightmove = kWalkRight[RandInt(0, 9)];
    b->strafeEnd = LevelTime() + RandInt(DVI(sv_botMinStrafeTime), DVI(sv_botMaxStrafeTime));
}

// ---- route usage penalty -------------------------------------------------------------------------------
// The engine search (0x8235F3F8) sums pathlink fDist and has no per-route cost. Before one bot searches, the links
// that leave a node on a teammate's current path are made dearer (x2 for every one of up to USE_MAXTEAMMATES
// teammates whose path passes the node) for the duration of that single call, then halved back. Doubling and halving
// a float is exact (no rounding, values here are 1..1e5), so nothing needs saving and the original values come back
// bit for bit. Both passes walk the same teammates and paths: nothing changes them in between (the search only writes
// this bot's own path, and this bot is skipped). The search runs on this thread inside FindPathTo.
// Layout read from the TU7 code: node +0x40 Links (0xC bytes each, float fDist first), +0x5C u16 wLinkCount;
// path_t entry i at i*0x1C, node number at +0x18, entry count at +0x380 (at most 0x20).
static void ScaleRouteUsage(gentity_s *self, float f)
{
    char *pd = *pathDataPtr;
    if (!pd)
        return;
    unsigned count = *reinterpret_cast<unsigned *>(pd + 4);
    char *nodes = *reinterpret_cast<char **>(pd + 8);
    int team = Team(self);
    int me = self->s.number;
    for (int j = 1, seen = 0; j < T4_MAX_CLIENTS && seen < USE_MAXTEAMMATES; j++)
    {
        int i = me + j;
        if (i >= T4_MAX_CLIENTS)
            i -= T4_MAX_CLIENTS;
        gentity_s *o = &g_entities[i];
        if (!o->client || Team(o) != team || !SV_IsClientBot(i))
            continue;
        char *path = g_bots[i].path;
        int len = PATH_LEN(path);
        if (len <= 0)
            continue;
        seen++;
        for (int k = 0; k < len; k++) // len <= 0x20: the engine caps it when it builds the path
        {
            unsigned n = *reinterpret_cast<unsigned *>(path + k * 0x1C + 0x18);
            if (n >= count)
                continue;
            char *node = nodes + n * 0x80;
            char *links = *reinterpret_cast<char **>(node + 0x40);
            int lc = *reinterpret_cast<short *>(node + 0x5C);
            if (!links || (unsigned)(lc - 1) >= 32)
                continue;
            for (int l = 0; l < lc; l++)
                *reinterpret_cast<float *>(links + l * 0xC) *= f;
        }
    }
}

static void FindPathTo(BotState *b, gentity_s *self, const float *goal)
{
    Path_Begin(b->path);
    ScaleRouteUsage(self, 2.0f);
    Path_FindPath(b->path, 0, Origin(self), goal, 0);
    ScaleRouteUsage(self, 0.5f);
    b->pathStartTime = LevelTime();
}

static bool FollowScriptGoal(BotState *b, gentity_s *self) // BO1 0x82366660 (PORT: no goal/bad_path notify)
{
    if (!(b->flags & BF_SCRIPTGOAL))
        return false;
    if (AtGoal(Origin(self), b, b->scriptGoalRadius))
        return true;
    if (PathExists(b) && AtGoal(b->scriptGoal, b, b->scriptGoalRadius))
        return true; // already walking there
    FindPathTo(b, self, b->scriptGoal);
    if (PathExists(b))
        return true;
    b->flags &= ~BF_SCRIPTGOAL; // no way there
    Path_Clear(b->path);
    return false;
}

// SPREAD-BEGIN ------------------------------------------------------------------------------------------------
// Spread rule (not in Black Ops): teammates that chase the same enemy from the same spot take the same node path and
// end up walking side by side. When a lower-numbered teammate bot is already within 200 units on the same enemy,
// this bot walks to a random path node near the enemy first (3-5 s), then chases it directly.
// Last-seen chase (not in Black Ops, MW2 Bot Warfare does the same with target.last_seen_pos): an enemy this bot has seen
// but cannot see now is chased to where it was last seen (lastKnownPos, tracked for 1 s after sight is lost), not to its
// live position. On arrival the bot gives up the unseen chase and roams. Enemies it never saw (hit by an unseen attacker,
// script enemy) keep the Black Ops behaviour.
static bool LostTrack(BotState *b, gentity_s *e)
{
    return e && b->enemyHidden && b->seenFor == e && b->huntDoneFor == e;
}
static const float *ChasePos(BotState *b, gentity_s *e)
{
    if (b->enemyHidden && b->seenFor == e)
        return b->lastKnownPos;
    return Origin(e);
}

#define SPREAD_NEAR 200.0f
#define SPREAD_ZMAX 100.0f
#define FLANK_MIN 150.0f
#define FLANK_MAX 700.0f
#define FLANK_ARRIVE 150.0f

static bool Crowded(gentity_s *self, gentity_s *e)
{
    int myTeam = Team(self);
    if (myTeam != 1 && myTeam != 2)
        return false; // FFA / spectators: no teammates
    int me = self->s.number;
    for (int i = 0; i < me && i < T4_MAX_CLIENTS; i++)
    {
        gentity_s *o = &g_entities[i];
        if (!Alive(o) || !SV_IsClientBot(i) || Team(o) != myTeam || g_bots[i].enemy != e)
            continue;
        const float *a = Origin(self);
        const float *c = Origin(o);
        if (fabsf(a[2] - c[2]) < SPREAD_ZMAX && DistSq(a, c) < SPREAD_NEAR * SPREAD_NEAR)
            return true;
    }
    return false;
}

static bool PickFlank(BotState *b, gentity_s *self, gentity_s *e)
{
    char *pd = *pathDataPtr;
    if (!pd)
        return false;
    int count = *reinterpret_cast<int *>(pd + 4);
    char *nodes = *reinterpret_cast<char **>(pd + 8);
    if (count <= 0 || !nodes)
        return false;
    for (int t = 0; t < 12; t++)
    {
        char *n = nodes + RandInt(0, count) * 0x80;
        if (*reinterpret_cast<int *>(n) != 1 || *reinterpret_cast<unsigned short *>(n + 0xA) != 0)
            continue;
        const float *p = reinterpret_cast<float *>(n + 0x14);
        float de = DistSq(p, ChasePos(b, e));
        if (de < FLANK_MIN * FLANK_MIN || de > FLANK_MAX * FLANK_MAX || DistSq(p, Origin(self)) < 100.0f * 100.0f)
            continue;
        b->flank[0] = p[0], b->flank[1] = p[1], b->flank[2] = p[2];
        b->flankFor = e;
        b->flankUntil = LevelTime() + RandInt(3000, 5001);
        b->flankCool = b->flankUntil + 6000;
        return true;
    }
    return false;
}

static void ChaseEnemy(BotState *b, gentity_s *self, gentity_s *e)
{
    int now = LevelTime();
    if (b->flankFor == e && now < b->flankUntil)
    {
        if (DistSq(Origin(self), b->flank) < FLANK_ARRIVE * FLANK_ARRIVE)
            b->flankUntil = 0; // arrived: chase directly
        else if (PathExists(b) && DistSq(PATH_GOAL(b->path), b->flank) < 64.0f * 64.0f)
            return; // already walking there
        else
        {
            FindPathTo(b, self, b->flank);
            if (PathExists(b))
                return;
            b->flankUntil = 0; // no way there
        }
    }
    else if (now >= b->flankCool && Crowded(self, e) && PickFlank(b, self, e))
    {
        FindPathTo(b, self, b->flank);
        if (PathExists(b))
            return;
        b->flankUntil = 0;
    }
    FindPathTo(b, self, ChasePos(b, e));
    if (!PathExists(b) && ChasePos(b, e) != Origin(e))
        FindPathTo(b, self, Origin(e)); // no way to the last seen spot: Black Ops behaviour
}
// SPREAD-END --------------------------------------------------------------------------------------------------

static void UpdatePath(BotState *b, gentity_s *self) // BO1 0x82366870 (hunt not ported)
{
    if (b->enemyHidden && FollowScriptGoal(b, self))
        return;
    void *ps = PS(self);
    // BO1 0x823668F8..0x82366980: only when roaming AND not moving:
    //   enemy in sight -> drop the roam path; otherwise drop it after 2 s stuck
    if ((b->flags & BF_ROAMING) && !IsMoving(ps))
    {
        if (!b->enemyHidden || (PathExists(b) && LevelTime() - b->pathStartTime >= 2000))
        {
            b->flags &= ~BF_ROAMING;
            Path_Clear(b->path);
        }
    }
    if (AtGoal(Origin(self), b, 0))
    {
        b->flags &= ~BF_ROAMING;
        Path_Clear(b->path);
        if (b->enemy)
        {
            b->flags |= BF_NEWENEMY;
            if (b->enemyHidden && b->seenFor == b->enemy && !(b->flankFor == b->enemy && LevelTime() < b->flankUntil))
                b->huntDoneFor = b->enemy; // end of the path to the last seen spot (not the end of a flank walk)
        }
    }
    if (!b->enemyHidden && (b->flags & BF_ROAMING))
    {
        b->flags &= ~BF_ROAMING;
        Path_Clear(b->path);
    }

    gentity_s *e = b->enemy;
    if (e && b->enemyHidden && b->seenFor == e && b->huntDoneFor != e && DistSq(Origin(self), b->lastKnownPos) < 128.0f * 128.0f)
        b->huntDoneFor = e; // standing at the last seen spot
    const bool lost = LostTrack(b, e);
    if (b->flags & BF_NEWENEMY)
    {
        b->flags &= ~(BF_NEWENEMY | BF_ROAMING);
        if (!e)
            return;
        if (!lost)
        {
            ChaseEnemy(b, self, e);
            return;
        }
    }
    else if (e && !lost && !AtGoal(ChasePos(b, e), b, 0))
    {
        ChaseEnemy(b, self, e);
        b->flags &= ~BF_ROAMING;
        return;
    }
    if (PathExists(b))
        return;
    // roam to a random usable path node
    char *pd = *pathDataPtr;
    if (!pd)
        return;
    int count = *reinterpret_cast<int *>(pd + 4);
    char *nodes = *reinterpret_cast<char **>(pd + 8);
    if (count <= 0 || !nodes)
        return;
    char *n = nodes + RandInt(0, count) * 0x80;
    if (*reinterpret_cast<int *>(n) != 1 || *reinterpret_cast<unsigned short *>(n + 0xA) != 0)
        return;
    b->flags |= BF_ROAMING;
    FindPathTo(b, self, reinterpret_cast<float *>(n + 0x14));
}

// ---------------------------------------------------------------- aiming (Bot_Aim.c) -----------------------
static float TurnYaw(BotState *b, float cur, float tgt, bool ads) // BO1 0x823657F8
{
    float speed = ads ? DV(sv_botYawSpeedAds) : DV(sv_botYawSpeed);
    float frac = (tgt - cur) * (1.0f / 360.0f);
    float diff = fabsf((frac - floorf(frac + 0.5f)) * 360.0f);
    float rate = speed;
    if (diff >= 100.0f)
    {
        rate = speed - (diff / 180.0f) * speed;
        if (rate < 1.0f)
            rate = 1.0f;
    }
    if (diff >= 50.0f)
        b->flags |= BF_BIGTURN;
    else
        b->flags &= ~BF_BIGTURN;
    return DiffTrackAngle(tgt, cur, rate, 0.05f);
}

static void HoldView(client_t *cl, usercmd_s *cmd)
{
    usercmd_s *last = reinterpret_cast<usercmd_s *>(reinterpret_cast<char *>(cl) + CL_LASTCMD);
    cmd->angles[0] = last->angles[0];
    cmd->angles[1] = last->angles[1];
    cmd->angles[2] = 0;
}

static void Aim(BotState *b, client_t *cl, gentity_s *self, usercmd_s *cmd) // BO1 0x82366B50
{
    void *ps = PS(self);
    char *wd = WeaponDef(ps);
    float eye[3], tgt[3], dir[3], ang[3];

    if ((b->enemy && b->forgetTime) || (!b->enemyHidden && (cmd->buttons & B_ADS) && PS_F(ps, PS_ADSFRAC) < 1.0f))
    {
        HoldView(cl, cmd);
        return;
    }
    if (!b->enemyHidden)
    { // enemy visible: predicted head, chest..head when close, feet with explosives
        gentity_s *e = b->enemy;
        PredictPosition(self, eye);
        eye[2] += PS_F(ps, PS_VIEWHEIGHT);
        if (e->client)
        {
            PredictPosition(e, tgt);
            float vh = PS_F(PS(e), PS_VIEWHEIGHT);
            float headZ = tgt[2] + vh, lowZ = tgt[2] + vh;
            float fight = wd ? WD_F(wd, WD_FIGHTDIST) : 0;
            if (DistSq(tgt, eye) < fight * fight)
                lowZ = tgt[2] + vh * (1.0f / 3.0f);
            tgt[2] = RandFloat(lowZ, headZ);
        }
        else
        {
            const float *o = Origin(e);
            tgt[0] = o[0], tgt[1] = o[1], tgt[2] = o[2] + 15.0f;
        }
        if (e->client && wd && WD_I(wd, WD_WEAPTYPE) == 2)
            tgt[2] = Origin(e)[2]; // projectile weapon: feet
        dir[0] = tgt[0] - eye[0], dir[1] = tgt[1] - eye[1], dir[2] = tgt[2] - eye[2];
        Normalize(dir);
        VecToAngles(dir, ang);
        if ((b->flags & BF_SPOTTED) || !b->pitchHoldEnd)
        {
            b->heldPitch = ang[0];
            b->pitchHoldEnd = LevelTime() + RandInt(DVI(sv_botMinPitchTime), DVI(sv_botMaxPitchTime));
        }
        ang[0] = b->heldPitch;
    }
    else if (!PathExists(b) && b->enemy)
    { // no path: look straight at the enemy
        EyePos(self, eye);
        const float *o = Origin(b->enemy);
        dir[0] = o[0] - eye[0], dir[1] = o[1] - eye[1], dir[2] = o[2] - eye[2];
        Normalize(dir);
        VecToAngles(dir, ang);
    }
    else if (b->enemy && b->lastSeenTime && LevelTime() - b->lastSeenTime < 5000)
    { // lost sight < 5 s: look at last known position
        Path_UpdateLookahead(b->path, Origin(self), 0, 0, 0, 1);
        EyePos(self, eye);
        if (DistSq(b->lastKnownPos, Origin(self)) < 4096.0f)
            b->lastSeenTime = 0;
        dir[0] = b->lastKnownPos[0] - eye[0], dir[1] = b->lastKnownPos[1] - eye[1];
        dir[2] = b->lastKnownPos[2] + 40.0f - eye[2];
        Normalize(dir);
        VecToAngles(dir, ang);
    }
    else
    { // walking: look along the path, random idle pitch
        Path_UpdateLookahead(b->path, Origin(self), 0, 0, 0, 1);
        VecToAngles(PATH_LOOKDIR(b->path), ang);
        float p = AngleNormalize180(ang[0]);
        if (fabsf(p) >= 75.0f)
            Path_Clear(b->path);
        if (fabsf(p) <= 5.0f && PS_F(ps, PS_ADSFRAC) <= 0.001f)
        {
            if (fabsf(PS_V(ps, PS_VIEWANGLES)[0] - b->heldPitch) > 0.5f || fabsf(b->heldPitch) > DV(sv_botPitchDown))
                b->heldPitch = RandFloat(DV(sv_botPitchUp), DV(sv_botPitchDown));
            ang[0] = b->heldPitch;
        }
    }

    bool ads = PS_F(ps, PS_ADSFRAC) > 0.0f;
    float *va = PS_V(ps, PS_VIEWANGLES);
    float yaw = TurnYaw(b, va[1], ang[1], ads);
    float speed = ads ? DV(sv_botPitchSpeedAds) : DV(sv_botPitchSpeed);
    float pitch = DiffTrackAngle(ang[0], va[0], speed, 0.05f);
    float *delta = PS_V(ps, PS_DELTA);
    cmd->angles[0] = ANGLE2SHORT(pitch - delta[0]);
    cmd->angles[1] = ANGLE2SHORT(yaw - delta[1]);
    cmd->angles[2] = ANGLE2SHORT(-delta[2]); // PORT: codxe stub subtracts delta for roll as well
}

// ---------------------------------------------------------------- ADS / sprint / crouch (Bot_Misc.c) ------
static void HoldButton(int key, int *endTime, dvar_s *mn, dvar_s *mx, usercmd_s *cmd, client_t *cl) // 0x823665E0
{
    usercmd_s *last = reinterpret_cast<usercmd_s *>(reinterpret_cast<char *>(cl) + CL_LASTCMD);
    cmd->buttons = static_cast<button_mask>(cmd->buttons | key);
    if (!(last->buttons & key))
        *endTime = LevelTime() + RandInt(DVI(mn), DVI(mx));
}

static void Sprint(BotState *b, gentity_s *self, usercmd_s *cmd) // BO1 0x82367400
{
    void *ps = PS(self);
    if (cmd->buttons & B_ADS)
        return;
    int ws = PS_I(ps, PS_WEAPONSTATE);
    if (ws != 0)
        return; // PORT: BO1 skips states 10..16 only
    if (!b->enemyHidden)
        return;
    float a[3];
    VecToAngles(PATH_LOOKDIR(b->path), a);
    if (fabsf(AngleNormalize180(PS_V(ps, PS_VIEWANGLES)[1] - a[1])) > 5.0f)
        return;
    if (PathExists(b) && PATH_REMAIN(b->path) >= DV(sv_botSprintDistance))
        cmd->buttons = static_cast<button_mask>(cmd->buttons | B_SPRINT);
}

static void Crouch(BotState *b, client_t *cl, gentity_s *self, usercmd_s *cmd) // BO1 0x82367298
{
    if (PathExists(b) && PATH_REMAIN(b->path) < DV(sv_botCrouchDistance) && Rand01() < 0.05f)
    {
        HoldButton(B_CROUCH, &b->crouchEnd, sv_botMinCrouchTime, sv_botMaxCrouchTime, cmd, cl);
        if (Rand01() < 0.2f)
            HoldButton(B_ADS, &b->adsEnd, sv_botMinAdsTime, sv_botMaxAdsTime, cmd, cl);
    }
    if (b->crouchEnd)
        cmd->buttons = static_cast<button_mask>((cmd->buttons & ~B_PRONE) | B_CROUCH);
    else
        cmd->buttons = static_cast<button_mask>(cmd->buttons & ~(B_CROUCH | B_PRONE));
    if (b->enemyHidden && !IsMoving(PS(self)) && PathExists(b) && !(b->flags & BF_BIGTURN))
        HoldButton(B_CROUCH, &b->crouchEnd, sv_botMinCrouchTime, sv_botMaxCrouchTime, cmd, cl);
}

static void Ads(BotState *b, client_t *cl, gentity_s *self, usercmd_s *cmd) // BO1 0x82367550
{
    void *ps = PS(self);
    char *wd = WeaponDef(ps);
    if (!b->enemyHidden && HasAmmoInClip(ps))
    {
        float c = DV(sv_botCloseDistance);
        bool hipOnly = !wd || WD_I(wd, WD_WEAPTYPE) != 0; // PORT: BO1 weapon flag 0x56A
        if (!hipOnly && b->enemyDistSq > c * c)
            HoldButton(B_ADS, &b->adsEnd, sv_botMinAdsTime, sv_botMaxAdsTime, cmd, cl);
        float r = wd ? WD_F(wd, WD_MAXDIST) : 0;
        if (b->enemyDistSq > r * r)
            cmd->forwardmove = 127; // close the distance
    }
    else if ((b->flags & BF_SCRIPTGOAL) && AtGoal(Origin(self), b, b->scriptGoalRadius))
    {
        cmd->forwardmove = 0; // at the script goal: stand
        cmd->rightmove = 0;
    }
    else
    {
        cmd->rightmove = 0;
        cmd->forwardmove = 127; // walk the path
    }
    if (b->adsEnd)
        cmd->buttons = static_cast<button_mask>(cmd->buttons | B_ADS);
    Sprint(b, self, cmd);
    Crouch(b, cl, self, cmd);
    if (b->flags & BF_BIGTURN)
    { // big turn: stop, no sprint
        cmd->forwardmove = 0;
        cmd->rightmove = 0;
        cmd->buttons = static_cast<button_mask>(cmd->buttons & ~B_SPRINT);
    }
    if (b->enemy && b->enemyHidden && b->lastSeenTime && LevelTime() - b->lastSeenTime < 5000)
    { // walk toward the path look-ahead relative to the view
        float fwd[3], right[3];
        AngleVectors(PS_V(ps, PS_VIEWANGLES), fwd, right);
        cmd->forwardmove = (char)(int)(Dot(PATH_LOOKDIR(b->path), fwd) * 127.0f);
        cmd->rightmove = (char)(int)(Dot(PATH_LOOKDIR(b->path), right) * 127.0f);
    }
}

static void Move(BotState *b, client_t *cl, gentity_s *self, usercmd_s *cmd) // BO1 0x82367800
{
    Strafe(b, self, cmd);
    UpdatePath(b, self);
    if (!PathExists(b) && b->enemy && b->enemyHidden)
    {
        Aim(b, cl, self, cmd);
        if (b->enemy && b->enemy->client)
        {
            RandomWalk(b, cmd);
            return;
        }
        cmd->forwardmove = 0;
        cmd->rightmove = 0;
        return;
    }
    if (!PathExists(b) && b->enemyHidden)
    {
        RandomWalk(b, cmd);
        return;
    }
    Aim(b, cl, self, cmd);
    Ads(b, cl, self, cmd);
}

// ---------------------------------------------------------------- firing (Bot_Fire.c, BO1 0x82367A38) ------
static void Fire(BotState *b, gentity_s *self, usercmd_s *cmd)
{
    if (b->enemyHidden || !b->enemy || b->enemy->health <= 0)
        return;
    if (b->enemyDistSq < 1600.0f && Rand01() < 0.75f)
    {
        cmd->buttons = static_cast<button_mask>(cmd->buttons | B_MELEE);
        return;
    }
    void *ps = PS(self);
    char *wd = WeaponDef(ps);
    if (!wd)
        return;
    bool hipOnly = WD_I(wd, WD_WEAPTYPE) != 0;
    if ((b->flags & BF_SPOTTED) || (!hipOnly && PS_F(ps, PS_ADSFRAC) < 1.0f))
    {
        float c = DV(sv_botCloseDistance);
        if (b->enemyDistSq > c * c)
            b->reactionEnd = LevelTime() + RandInt(DVI(sv_botMinReactionTime), DVI(sv_botMaxReactionTime));
        else
            b->reactionEnd = LevelTime();
    }
    if (LevelTime() < b->reactionEnd)
        return;
    if (!HasAmmoInClip(ps))
        return;
    int ft = WD_I(wd, WD_FIRETYPE);
    if (ft != 0 && LevelTime() < b->nextFireTime)
        return; // semi/burst pacing (PORT: BO1 also exempts fire type 6)

    if (PS_I(ps, PS_WEAPONSTATE) == 0 && Rand01() < 0.75f)
    {
        bool player = b->enemy->client != NULL;
        if (Rand01() < 0.005f)
            cmd->buttons = static_cast<button_mask>(cmd->buttons | B_FRAG);
        else if (Rand01() < 0.005f)
            cmd->buttons = static_cast<button_mask>(cmd->buttons | B_SMOKE);
        else if (player && b->enemyDistSq < 2048.0f * 2048.0f && Rand01() < 0.05f)
            cmd->buttons = static_cast<button_mask>(cmd->buttons | B_SMOKE);
        else if (player && b->enemyDistSq < 2048.0f * 2048.0f && Rand01() < 0.05f)
            cmd->buttons = static_cast<button_mask>(cmd->buttons | B_FRAG);
        else if (cmd->buttons & B_ADS)
        {
            if (PS_F(ps, PS_ADSFRAC) >= 1.0f)
                cmd->buttons = static_cast<button_mask>(cmd->buttons | B_ATTACK);
        }
        else
            cmd->buttons = static_cast<button_mask>(cmd->buttons | B_ATTACK);
    }
    if (cmd->buttons & B_ATTACK)
        b->nextFireTime = LevelTime() + RandInt(DVI(sv_botMinFireTime), DVI(sv_botMaxFireTime));
}

// ---------------------------------------------------------------- reload (BO1 0x82367948) ------------------
static void Reload(BotState *b, gentity_s *self, usercmd_s *cmd)
{
    void *ps = PS(self);
    char *wd = WeaponDef(ps);
    if (!wd || PS_I(ps, PS_WEAPONSTATE) != 0)
        return;
    int w = PS_I(ps, PS_WEAPON);
    int clip = reinterpret_cast<int *>(reinterpret_cast<char *>(ps) + PS_AMMOCLIP)[BG_ClipForWeapon(w)];
    int size = WD_I(wd, WD_CLIPSIZE);
    if (clip > 999)
        clip = 999;
    if (size > 999)
        size = 999;
    if ((float)clip > WD_F(wd, WD_LOWAMMO) * (float)size)
        return;
    if (b->enemyHidden || Rand01() < 0.1f)
        cmd->buttons = static_cast<button_mask>(cmd->buttons | B_RELOAD);
}

// ---------------------------------------------------------------- root (BO1 SV_BotThink 0x82367E48) -------
void BotBrain_Think(client_t *cl, usercmd_s *cmd)
{
    const int clientNum = cl - svsHeader->clients;
    if (clientNum < 0 || clientNum >= T4_MAX_CLIENTS)
        return;
    BotState *b = &g_bots[clientNum];
    gentity_s *self = &g_entities[clientNum];

    usercmd_s *last = reinterpret_cast<usercmd_s *>(reinterpret_cast<char *>(cl) + CL_LASTCMD);
    int keepWeapon = last->weapon;
    bool switching = false;
    // BO1 SV_BotThink starts from a copy of the previous command (memcpy cl+0x5134), then clears the buttons:
    // walk/strafe directions and view angles carry over until a step changes them.
    cmd->forwardmove = last->forwardmove;
    cmd->rightmove = last->rightmove;
    cmd->angles[0] = last->angles[0];
    cmd->angles[1] = last->angles[1];
    cmd->angles[2] = last->angles[2];
    // cmd->buttons arrives holding only what the script asked for (the hook keeps just the use button: botAction("+use"), bomb
    // plant/defuse); the brain adds every other button below.

    if (!self->client)
        return;
    void *ps = PS(self);
    cmd->weapon = static_cast<unsigned char>(PS_I(ps, PS_WEAPON) ? PS_I(ps, PS_WEAPON) : keepWeapon);
    // PORT: BO1 weapon choice (0x82365568) lives in bot_spawn.gsc; it asks with switchtoweapon (BotBrain_RequestWeapon)

    if (!Alive(self))
    { // dead / spectating: wipe memory
        memset(b, 0, sizeof(*b));
        Path_Begin(b->path);
        return;
    }

    if (fabsf(b->cachedFov - DV(sv_botFov)) > 0.0001f || b->fovCos == 0)
    {
        b->cachedFov = DV(sv_botFov);
        b->fovCos = cosf(DV(sv_botFov) * 0.5f * (3.14159265f / 180.0f));
    }

    int now = LevelTime();
    if (now >= b->adsEnd)
        b->adsEnd = 0;
    if (now >= b->pitchHoldEnd)
        b->pitchHoldEnd = 0;
    if (now >= b->crouchEnd)
        b->crouchEnd = 0;

    if (b->wantWeapon)
    {
        if (PS_I(ps, PS_WEAPON) == b->wantWeapon || now >= b->wantUntil)
            b->wantWeapon = 0;
        else
        {
            cmd->weapon = static_cast<unsigned char>(b->wantWeapon);
            switching = true;
        }
    }

    UpdateThreat(b, self);
    UpdateVisibility(b, self);
    Move(b, cl, self, cmd);
    Fire(b, self, cmd);
    Reload(b, self, cmd);
    if (switching) // a reload would block the switch
        cmd->buttons = static_cast<button_mask>(cmd->buttons & ~B_RELOAD);
}

} // namespace mp
} // namespace t4
