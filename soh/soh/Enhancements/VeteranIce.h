#pragma once

#include <libultraship/libultra.h>

struct Actor;
struct PlayState;

// Our own text numbers, replaced as the textbox opens
#define VETERAN_TEXT_TABLET 0x7F10
#define VETERAN_TEXT_PLAQUE 0x7F11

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
// True while the reward chest is being spawned without its usual object.
s32 VeteranIce_IsSpawning(void);
// Grown Link is standing on the revealed mark, so may aim almost straight up.
s32 VeteranIce_OnMoonMark(void);

// Kept on the save by VeteranOverworld.cpp: 0 none, 1 tablet read, 2 plaque read, 3 moon struck.
s32 VeteranOverworld_IceStage(void);
void VeteranOverworld_SetIceStage(s32 stage);
void VeteranOverworld_Notify(const char* message);
#ifdef __cplusplus
}
#endif
