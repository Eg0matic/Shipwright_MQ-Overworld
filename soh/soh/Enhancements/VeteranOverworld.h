#pragma once

#include <libultraship/libultra.h>

#define CVAR_VETERAN_NAME CVAR_ENHANCEMENT("VeteranOverworld")

#ifdef __cplusplus
extern "C" {
#endif
// The setting is on and the save is a normal one.
s32 VeteranOverworld_IsActive(void);
// The mask with this upgrade is being worn.
s32 VeteranOverworld_WearingBunny(void);
s32 VeteranOverworld_WearingKeaton(void);
s32 VeteranOverworld_WearingGoron(void);
// The player's own setting, raised while the upgraded mask is worn.
s32 VeteranOverworld_ClimbSpeed(void);
s32 VeteranOverworld_BlockPushSpeed(void);
#ifdef __cplusplus
}
#endif
