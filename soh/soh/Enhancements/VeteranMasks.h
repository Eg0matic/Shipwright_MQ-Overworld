#pragma once

#include "z64.h"

// The head limb matrix from the latest player draw.
extern MtxF gVeteranHeadMtxF;

// Draws the Hero's Mask (hero != 0) or the Stone Mask on the head limb matrix.
void VeteranMasks_Draw(PlayState* play, MtxF* head, s32 hero);
