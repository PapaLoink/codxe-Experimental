#pragma once

#include "pch.h"

namespace t4
{
namespace mp
{

// Port of the Black Ops (T5) engine bot AI (SV_BotThink, BO1 MP 0x82367E48) to World at War MP (TU7).
//
// Fills the test-client usercmd every server frame. Called from SVBots' SV_BotUserMove hook when
// sv_botBrain is 1. Settings use the Black Ops dvar names and defaults (sv_botFov, sv_botYawSpeed, ...).

void BotBrain_RegisterDvars();
bool BotBrain_Enabled();
void BotBrain_Think(client_t *cl, usercmd_s *cmd); // cmd is pre-filled with serverTime
void BotBrain_Reset();                              // on VM shutdown / map change

} // namespace mp
} // namespace t4
