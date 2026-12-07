// Native port of codxe's ui.cpp: 24 players in System Link / private lobby, splitscreen map list handling.
#include "nat.h"

extern "C" void hook_Menus_OpenByName(UiContext *dc, const char *menuName)
{
    typedef void (*Fn)(UiContext *, const char *);
    Fn orig = ORIG(Menus_OpenByName, Fn);
    if (strcmp(menuName, "menu_gamesetup_splitscreen") == 0)
        Cbuf_ExecuteBuffer(0, 0, "set splitscreen 0");

    orig(dc, menuName);

    if (strcmp(menuName, "menu_xboxlive_privatelobby") == 0)
        Cbuf_AddText(0, "set party_maxplayers 24");
    else if (strcmp(menuName, "menu_gamesetup_systemlink") == 0)
        Cbuf_AddText(0, "set sv_maxclients 24");
    else if (strcmp(menuName, "systemlink_popup") == 0)
    {
        // our System Link menu just opened: show "READING SAVE DEVICE" on the next frame (NatReadingPopup)
        NG *g = Ng();
        if (g)
            g->rsdRequest = 1;
    }
}

// WaW's handler for "controller N signed out" (0x822E1CD8), called by the sign-in check (0x822E2B88) before the menus are
// rebuilt. The rebuild picks System Link (menu type 9, chooser 0x822AEEB8) whenever the "systemlink" dvar is on, which
// put a signed-out player into the System Link menu. MW2 (0x823381C8, disconnectOnSignOut) turns systemlink off when
// the active profile signs out and sends the player to the main menu: same here once no profile is signed in.
extern "C" int hook_SignedOut(int controller, const char **errorMessage)
{
    typedef int (*Fn)(int, const char **);
    const int r = ORIG(SignedOut, Fn)(controller, errorMessage);
    bool anySignedIn = false;
    for (u32 c = 0; c < 4; ++c)
        if (pSignin(c) != 0)
            anySignedIn = true;
    if (!anySignedIn)
        Dvar_SetBoolByName("systemlink", false);
    return r;
}

extern "C" void hook_UI_RunMenuScript(int localClientNum, const char **args, const char *actualScript)
{
    typedef void (*Fn)(int, const char **, const char *);
    const char *argCopy = *args;
    char parsedCommand[1024];

    if (!String_Parse(&argCopy, parsedCommand, sizeof(parsedCommand)))
        return;

    if (strcmp(parsedCommand, "StartServer") == 0)
    {
        if (Menu_IsMenuOpenAndVisible(localClientNum, "menu_gamesetup_splitscreen"))
            Cbuf_ExecuteBuffer(0, 0, "set splitscreen 1");
    }

    ORIG(UI_RunMenuScript, Fn)(localClientNum, args, actualScript);
}
