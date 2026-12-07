// List of engine functions that are hooked: X(name, engine address). The patcher (patch_native.py) reads this list,
// puts a branch to hook_<name> at each address and builds a trampoline (the displaced first instruction + a branch back)
// at TRAMP_BASE + 16 * index. The native code calls the original through ORIG(name, type).
#define NAT_HOOKS(X) \
    X(UI_Refresh, 0x822A4D48) \
    X(Scr_AddSourceBuffer, 0x82339EF8) \
    X(Scr_GetFunction, 0x822416B0) \
    X(Player_GetMethod, 0x82211398) \
    X(Scr_ShutdownSystem, 0x82345388) \
    X(Com_InitDvars, 0x82272BF8) \
    X(G_SelectWeaponIndex, 0x82260C38) \
    X(SV_BotUserMove, 0x8228AB98) \
    X(Menus_OpenByName, 0x822AFE88) \
    X(UI_RunMenuScript, 0x822A29B8) \
    X(SignedOut, 0x822E1CD8)

enum
{
#define X(n, a) HK_##n,
    NAT_HOOKS(X)
#undef X
        HK_COUNT
};

#define TRAMP_BASE 0x8247FE50u
#define ORIG(n, T) ((T)(TRAMP_BASE + 16u * HK_##n))
