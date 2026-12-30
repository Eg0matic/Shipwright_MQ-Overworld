#pragma once

#include <libultraship/libultra.h>

struct Actor;
struct PlayState;

#ifdef __cplusplus
extern "C" {
#endif
// The id our props were registered under, set before any of them is spawned.
extern s16 gVeteranPropActorId;
void VeteranProp_Init(struct Actor* thisx, struct PlayState* play);
void VeteranProp_Destroy(struct Actor* thisx, struct PlayState* play);
void VeteranProp_Update(struct Actor* thisx, struct PlayState* play);
void VeteranProp_Draw(struct Actor* thisx, struct PlayState* play);
s32 VeteranProp_InstanceSize(void);

// Run every frame: keeps the pillar, time block, hole and cave target in place.
void VeteranGrave_Update(struct PlayState* play);
// Forgets the crypt once Link has arrived anywhere else.
void VeteranGrave_OnSceneInit(s16 sceneNum);
// True while one of our own actors is being spawned without its usual object.
s32 VeteranGrave_IsSpawning(void);
// The hidden cave under the Graveyard ledge.
s32 VeteranGrave_IsCave(struct PlayState* play);
s32 VeteranGrave_IsCaveChest(struct PlayState* play, struct Actor* actor);
// Removes the grotto's own chest and remembers which way it faced.
void VeteranGrave_TakeCaveChest(struct Actor* chest);

// Kept on the save by VeteranOverworld.cpp
s32 VeteranOverworld_GraveBlockCleared(void);
void VeteranOverworld_ClearGraveBlock(void);
#ifdef __cplusplus
}
#endif
