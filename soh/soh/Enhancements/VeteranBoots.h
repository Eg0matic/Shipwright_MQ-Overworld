#pragma once

#include "z64.h"

// The foot limb matrices from the latest player draw, left then right.
extern MtxF gVeteranFootMtxF[2];

// Draws the Pegasus Boots' wings on both ankles.
void VeteranBoots_Draw(PlayState* play);
