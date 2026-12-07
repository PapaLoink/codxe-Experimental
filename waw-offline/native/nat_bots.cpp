// Native port of codxe's sv_bots.cpp hooks (the GSC-facing methods are in nat_gsc.cpp, the engine bot AI in nat_brain.cpp).
#include "nat.h"

namespace t4
{
namespace mp
{
void BotBrain_RegisterDvars();
bool BotBrain_Enabled();
void BotBrain_Think(client_t *cl, usercmd_s *cmd);
void BotBrain_Reset();
void BotBrain_RequestWeapon(int clientNum, int weapon);
} // namespace mp
} // namespace t4

void NatBotsReset(NG *g)
{
    (void)g;
    BotBrain_Reset();
}

extern "C" void hook_G_SelectWeaponIndex(int clientNum, int iWeaponIndex)
{
    typedef void (*Fn)(int, int);
    NG *g = Ng();
    if (g && clientNum >= 0 && clientNum < T4_MAX_CLIENTS)
    {
        g->botai[clientNum].weapon = (unsigned char)iWeaponIndex;
        BotBrain_RequestWeapon(clientNum, iWeaponIndex & 0xFF);
    }
    ORIG(G_SelectWeaponIndex, Fn)(clientNum, iWeaponIndex);
}

// replaces SV_BotUserMove entirely (like codxe)
extern "C" void hook_SV_BotUserMove(client_t *cl)
{
    NG *g = Ng();
    if (!g)
        return;
    if (!cl || !cl->gentity)
        return;
    const int clientNum = (int)(cl - svsHeader->clients);
    if (clientNum < 0 || clientNum >= T4_MAX_CLIENTS)
        return;

    BotMove *b = &g->botai[clientNum];
    usercmd_s cmd;
    memset(&cmd, 0, sizeof(cmd));
    cmd.serverTime = svsHeader->time;
    cmd.buttons = (button_mask)(b->buttons & KEY_USE); // only the use button comes from script; the brain owns the rest
    cmd.weapon = b->weapon;
    cmd.forwardmove = b->has_move ? b->forwardmove : 0;
    cmd.rightmove = b->has_move ? b->rightmove : 0;
    cmd.meleeChargeYaw = b->melee_charge_yaw;
    cmd.meleeChargeDist = b->melee_charge_dist;

    if (b->has_angles)
    {
        const gclient_s *client = &level->clients[clientNum];
        cmd.angles[T4_PITCH] = ANGLE2SHORT(b->angles[T4_PITCH] - client->ps.delta_angles[T4_PITCH]);
        cmd.angles[T4_YAW] = ANGLE2SHORT(b->angles[T4_YAW] - client->ps.delta_angles[T4_YAW]);
        cmd.angles[T4_ROLL] = ANGLE2SHORT(b->angles[T4_ROLL] - client->ps.delta_angles[T4_ROLL]);
    }

    if (BotBrain_Enabled())
        BotBrain_Think(cl, &cmd);

    cl->header.deltaMessage = -1;
    SV_ClientThink(cl, &cmd);
}

extern "C" void hook_Com_InitDvars()
{
    typedef void (*Fn)();
    ORIG(Com_InitDvars, Fn)();
    if (Ng())
        BotBrain_RegisterDvars();
}
