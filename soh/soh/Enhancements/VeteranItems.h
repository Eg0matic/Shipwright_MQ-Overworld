#pragma once

#include "z64.h"

// The rewards Link can be shown holding up
typedef enum {
    VETERAN_ITEM_NONE,
    VETERAN_ITEM_PEGASUS_BOOTS,
    VETERAN_ITEM_HORSESHOES,
    VETERAN_ITEM_BOOMERANG,
    VETERAN_ITEM_GERUDO_KEY,
    VETERAN_ITEM_STAR_METAL,
    VETERAN_ITEM_CODEX,
    VETERAN_ITEM_REFORGED_SWORD,
    VETERAN_ITEM_WHETSTONE,
    VETERAN_ITEM_GORON_CHARM,
    VETERAN_ITEM_FOX_CHARM,
    VETERAN_ITEM_HERO_MASK,
    VETERAN_ITEM_STONE_MASK,
    VETERAN_ITEM_MAX,
} VeteranItem;

#ifdef __cplusplus
extern "C" {
#endif

// Draws the reward on the current matrix, in place of the held item model
void VeteranItems_Draw(PlayState* play, s32 item);

#ifdef __cplusplus
}
#endif
