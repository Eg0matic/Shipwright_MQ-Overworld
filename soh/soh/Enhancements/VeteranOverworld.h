#pragma once

#include <libultraship/libultra.h>

struct Actor;
struct PlayState;
struct Player;

#define CVAR_VETERAN_NAME CVAR_ENHANCEMENT("VeteranOverworld")

#ifdef __cplusplus
extern "C" {
#endif
// The setting is on and the save is a normal one.
s32 VeteranOverworld_IsActive(void);
// The charm has been found on this save.
s32 VeteranOverworld_HasRabbitCharm(void);

// The adult Running Man's race, which now wins the Pegasus Boots. Provisional target, in seconds.
#define VETERAN_RACE_TARGET 180
#define VETERAN_TEXT_RUNNER 0x7F13
// The boots are still to be won, the race has been run on foot, and there is time left.
s32 VeteranOverworld_BootsRaceOpen(void);
// Tells the player their time as they reach the finish.
void VeteranOverworld_ShowRaceTime(void);
// Epona gallops faster once Malon's race is won.
s32 VeteranOverworld_HasGoldenHorseshoes(void);
// The charm is held and the boots it stands for are on.
s32 VeteranOverworld_WearingPegasusBoots(void);
s32 VeteranOverworld_HasFoxCharm(void);
s32 VeteranOverworld_HasGoronCharm(void);
// The Hero's Mask is on Link's face.
s32 VeteranOverworld_WearingHeroMask(void);
// The Stone Mask is on: respawning field enemies stay away and Peahats stay rooted.
s32 VeteranOverworld_WearingStoneMask(void);
// The player's own setting, raised once the charm is found.
s32 VeteranOverworld_ClimbSpeed(void);
s32 VeteranOverworld_BlockPushSpeed(void);
// The Magic Boomerang has been found: instant recall and up to three enemies per throw.
s32 VeteranOverworld_HasMagicBoomerang(void);
// Medigoron has reforged the Kokiri Sword, which now does double damage.
s32 VeteranOverworld_HasReforgedSword(void);
// The Master Sword upgrade has been found: half as much damage again.
s32 VeteranOverworld_HasMasterUpgrade(void);
// Draws one of our rewards over Link's head in place of the green rupee that stands in for it.
s32 VeteranOverworld_DrawHeldItem(struct PlayState* play, struct Player* player);
// The chest is our locked one, and Link cannot open it yet.
s32 VeteranOverworld_ChestIsLocked(struct Actor* chest);
#ifdef __cplusplus
}
#endif
