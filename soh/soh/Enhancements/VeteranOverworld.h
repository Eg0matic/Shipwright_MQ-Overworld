#pragma once

#include <libultraship/libultra.h>

#define CVAR_VETERAN_NAME CVAR_ENHANCEMENT("VeteranOverworld")

#ifdef __cplusplus
extern "C" {
#endif
// The setting is on and the save is a normal one.
s32 VeteranOverworld_IsActive(void);
// The charm has been found on this save.
s32 VeteranOverworld_HasRabbitCharm(void);
s32 VeteranOverworld_HasFoxCharm(void);
s32 VeteranOverworld_HasGoronCharm(void);
// The Hero's Mask is on Link's face.
s32 VeteranOverworld_WearingHeroMask(void);
// The Stone Mask is on: respawning field enemies stay away and Peahats stay rooted.
s32 VeteranOverworld_WearingStoneMask(void);
// The player's own setting, raised once the charm is found.
s32 VeteranOverworld_ClimbSpeed(void);
s32 VeteranOverworld_BlockPushSpeed(void);
#ifdef __cplusplus
}
#endif
