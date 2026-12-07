// Shared declarations for the native (no codxe, no CRT) WaW additions.
// Rule: the cave is read-only. There are NO mutable globals: everything mutable lives in the NG block, which is
// allocated at a fixed address on first use (see Ng()).
#pragma once
#include <stddef.h>
#include <stdarg.h>
#include <cstdint>
#include <cstddef>

typedef unsigned int u32;
typedef unsigned long long u64;

struct D3DBaseTexture;
struct D3DTexture;
struct D3DVolumeTexture;
struct D3DCubeTexture;
#include "structs.h"
#include "symbols.h"
#include "nat_hooks.h"
#include "profile_saver.h"

using namespace t4::mp;

inline void *operator new(size_t, void *p)
{
    return p;
}

// ---- engine / kernel functions (TU7 image) ------------------------------------------------------------------------
typedef int (*CreateFile_t)(const char *name, u32 access, u32 share, void *sec, u32 disp, u32 flags, void *tmpl);
typedef int (*ReadFile_t)(int h, void *buf, u32 size, u32 *read, void *ovl);
typedef int (*CloseHandle_t)(int h);
typedef u32 (*GetFileSize_t)(int h, u32 *high);
typedef void *(*VirtualAlloc_t)(void *addr, u32 size, u32 type, u32 prot);
typedef u32 (*Signin_t)(u32 controller);
typedef int (*NtWriteFile_t)(int h, void *ev, void *apc, void *ctx, u32 *iosb, const void *buf, u32 len, u64 *pos);
typedef void (*KeQuerySystemTime_t)(u64 *t);
typedef u32 (*MmQueryAddressProtect_t)(void *addr);

#define FN(T, A) ((T)(A))
#define pCreateFile FN(CreateFile_t, 0x82390928)
#define pReadFile FN(ReadFile_t, 0x82390b20)
#define pCloseHandle FN(CloseHandle_t, 0x82390878)
#define pGetFileSize FN(GetFileSize_t, 0x823908c0)
#define pVirtualAlloc FN(VirtualAlloc_t, 0x82391290)
#define pSignin FN(Signin_t, 0x823900E0)
#define pNtWriteFile FN(NtWriteFile_t, 0x82463cf4)
#define pKeQuerySystemTime FN(KeQuerySystemTime_t, 0x82463db4)
#define pMmQueryAddressProtect FN(MmQueryAddressProtect_t, 0x82463854)

// ---- mod location -----------------------------------------------------------------------------------------------
#ifdef USE_TEST_BASE
#define MOD_BASE "game:\\_codxe\\mods\\bot_warfare\\"
#define PROFILE_BASE "cache0:\\"
#else
#define MOD_BASE "game:\\_codxe\\mods\\bot_warfare\\"
#define PROFILE_BASE "game:\\_codxe\\mods\\bot_warfare\\profiles\\"
#endif

// ---- the NG block ------------------------------------------------------------------------------------------------------
#define NG_MAGIC 0x57415753u
#define NG_BASE 0x6E000000u
#define NG_SIZE 0x100000u
#define BRAIN_BYTES 0x8000

#define MAX_SCRIPT_FILEHANDLES 8
#define SCRIPT_LINE_MAX 1024
struct ScriptFile
{
    int h;           // engine handle, 0 = free
    int mode;        // 0 read, 1 write
    u32 readPos;     // bytes consumed of the read buffer
    u32 readLen;
    u64 writePos;
    unsigned char *rbuf; // read buffer (whole file), allocated from the NG arena
    char name[96];
};

struct BotMove
{
    int buttons;
    unsigned char weapon;
    bool has_move;
    char forwardmove;
    char rightmove;
    bool has_angles;
    float angles[3];
    float melee_charge_yaw;
    unsigned char melee_charge_dist;
};

struct NG
{
    u32 magic;
    u32 arenaUsed;
    profsaver::Saver saver;
    char logPath[profsaver::PATH_LEN];
    char log[6000];
    int logLen;
    ScriptFile files[MAX_SCRIPT_FILEHANDLES];
    BotMove botai[T4_MAX_CLIENTS];
    unsigned char brain[BRAIN_BYTES]; // BrainG of nat_brain.cpp
    char uiKey[profsaver::KEY_LEN];   // profile whose stats panel (ui_xp.cfg) is active
    int uiKeyValid;
    int rsdOpen;                      // "READING SAVE DEVICE" popup shown by us
    unsigned rsdSince;
    int rsdRequest;                   // System Link menu was just opened (set by hook_Menus_OpenByName)
    char rsdShown[profsaver::KEY_LEN]; // profile the popup was already shown for in this game launch
    char xpLast[256];                  // last "ui_xpsave" text seen (written, or ignored because it is stale)
    unsigned xpLastLevel;              // level clock at the previous check
    int xpIdle;                        // checks in a row with a still level clock (menus)
    unsigned char arena[1];   // bump allocator area (must be last)
};

NG *Ng(); // 0 when the block cannot be used (hooks then fall back to the original function)
void *NgAlloc(NG *g, u32 size);
void NgLog(NG *g, const char *line);

// helpers
int NatRawWrite(const char *path, const unsigned char *buf, int size);
int NatStrICmp(const char *a, const char *b);
void NatTick();
unsigned NatNowMs();

// script side
void NatScriptsShutdown();
