#pragma once

#include "z64.h"

// The foot limb matrices from the latest player draw, left then right.
extern MtxF gVeteranFootMtxF[2];

// Remembers where the feet are. Call for every limb after it is drawn.
void VeteranBoots_PostLimbDraw(PlayState* play, s32 limbIndex, Gfx** dList, Vec3s* rot, void* arg);

// Draws the Pegasus Boots' wings on both ankles.
void VeteranBoots_Draw(PlayState* play);
