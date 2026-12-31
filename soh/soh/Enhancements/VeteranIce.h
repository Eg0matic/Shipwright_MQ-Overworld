#pragma once

#include <libultraship/libultra.h>
#include "z64math.h"

struct Actor;
struct PlayState;

// Our own text numbers, replaced as the textbox opens
#define VETERAN_TEXT_TABLET 0x7F10
#define VETERAN_TEXT_PLAQUE 0x7F11
// The game's own "You got the Ice Arrows" message
#define VETERAN_TEXT_ICE_ARROWS 0x71

#ifdef __cplusplus
extern "C" {
#endif
// The id our props were registered under, set before any of them is spawned.
extern s16 gVeteranIceActorId;
void VeteranIce_Init(struct Actor* thisx, struct PlayState* play);
void VeteranIce_Destroy(struct Actor* thisx, struct PlayState* play);
void VeteranIce_UpdateActor(struct Actor* thisx, struct PlayState* play);
void VeteranIce_Draw(struct Actor* thisx, struct PlayState* play);
s32 VeteranIce_InstanceSize(void);

// Run every frame: keeps the tablet, alcove, moon mark and chest in place and watches for the shot.
void VeteranIce_Update(struct PlayState* play);
// Puts the windmill wall back as the game made it.
void VeteranIce_CloseWall(void);
// Takes the Sun's Song for the quest when it is played on the moon mark.
s32 VeteranIce_CatchSunsSong(struct PlayState* play);
// Where the summoned moon should be drawn, if it has been called up.
s32 VeteranIce_SummonedMoon(struct PlayState* play, Vec3f* direction);

// Kept on the save by VeteranOverworld.cpp: 0 none, 1 tablet read, 2 plaque read, 3 moon struck.
s32 VeteranOverworld_IceStage(void);
void VeteranOverworld_SetIceStage(s32 stage);
void VeteranOverworld_Notify(const char* message);
#ifdef __cplusplus
}
#endif
