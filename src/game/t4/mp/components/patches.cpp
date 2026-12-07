#include "pch.h"
#include "patches.h"
#include "events.h"

namespace t4
{
namespace mp
{

void DisableFastfileRsaChecks()
{
    // DBX_AuthLoad_ValidateHash
    *(volatile uint32_t *)0x821D7E9C = 0x60000000;
    *(volatile uint32_t *)0x821D7F94 = 0x60000000;
    *(volatile uint32_t *)0x821D7FE4 = 0x60000000;

    // DBX_AuthLoad_ValidateSignature
    *(volatile uint32_t *)0x821D7EB4 = 0x60000000;
}

void EnableExplosiveKnockback()
{
    // sub_8220D2D0
    // Patches NO_KNOCKBACK flag check, allowing knockback regardless of flags.
    *(volatile uint32_t *)0x8220D2E8 = 0x60000000; // NOP replaces bnelr
}

void EnableRocketJumping()
{
    // Weapon_RocketLauncher_Fire
    *(volatile uint32_t *)0x8225F98C = 0x60000000;
    *(volatile uint32_t *)0x8225F990 = 0x60000000;
}

// Offline profile persistence: WaW only loads/saves stats (statset, uploadstats, updategamerprofile) for an Xbox Live
// sign-in. Make the sign-in test accept any signed-in profile so the game uses the local profile like a Live one.
// Each patch only applies if the original instruction is found (guards against another title update).
static void PatchIf(uint32_t addr, uint32_t expected, uint32_t value)
{
    volatile uint32_t *p = (volatile uint32_t *)addr;
    if (*p == expected)
        *p = value;
}

void EnableOfflineProfileStats()
{
    // per-client "stats downloaded" flag checks (set stat / get stat): always take the stats-available branch.
    // The sign-in (Live) check is NOT patched: offline stats are stored by profile_stats.cpp instead.
    PatchIf(0x822EB9FC, 0x409A0070, 0x48000070);
    PatchIf(0x822EBC88, 0x409A0034, 0x48000034);
}

Patches::Patches()
{
    DisableFastfileRsaChecks();
    EnableExplosiveKnockback();
    EnableRocketJumping();
    EnableOfflineProfileStats();

    // default loc_warnings off to prevent console spam
    *(volatile uint8_t *)0x82292ABF = 0x0;
}
} // namespace mp
} // namespace t4
