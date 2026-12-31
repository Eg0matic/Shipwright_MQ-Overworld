// Draws the model Link holds up for each Veteran Overworld reward. Some are the game's own item models
// in new colours; the rest are in VeteranItemModels.h.

#include "global.h"
#include "soh/OTRGlobals.h"
#include "soh/ResourceManagerHelpers.h"
#include "soh/Enhancements/VeteranItems.h"
#include "soh/Enhancements/VeteranMasks.h"
#include "soh/Enhancements/VeteranItemModels.h"
#include "objects/object_gi_boomerang/object_gi_boomerang.h"
#include "objects/object_gi_hoverboots/object_gi_hoverboots.h"
#include "objects/object_gi_key/object_gi_key.h"

#define COLOR(r, g, b) (((u32)(r) << 24) | ((g) << 16) | ((b) << 8) | 0xFF)

typedef struct {
    u32 from;
    u32 prim;
    u32 env;
} Recolor;

static const Recolor sBootColors[] = {
    { COLOR(255, 255, 200), COLOR(176, 120, 62), COLOR(52, 28, 8) },
    { COLOR(210, 210, 130), COLOR(214, 160, 92), COLOR(70, 40, 12) },
    { COLOR(150, 100, 0), COLOR(150, 96, 40), COLOR(52, 30, 8) },
    { COLOR(230, 230, 160), COLOR(255, 255, 255), COLOR(140, 150, 185) }, // the wings
    { 0 },
};

static const Recolor sBoomerangColors[] = {
    { COLOR(160, 100, 0), COLOR(90, 60, 190), COLOR(24, 10, 62) },
    { COLOR(50, 200, 0), COLOR(255, 215, 60), COLOR(110, 70, 0) },
    { COLOR(255, 50, 150), COLOR(60, 255, 210), COLOR(0, 80, 60) },
    { 0 },
};

static const Recolor sKeyColors[] = {
    { COLOR(255, 255, 255), COLOR(188, 112, 62), COLOR(62, 28, 14) },
    { 0 },
};

// A copy of one of the game's display lists with some of its colours swapped, leaving the original alone
typedef struct {
    Gfx dl[512];
    u8 state; // 0 not made yet, 1 ready, 2 could not be made
} RecolouredDL;

static RecolouredDL sBootsDL;
static RecolouredDL sBoomerangDL;
static RecolouredDL sKeyDL;

static Gfx* Recolour(RecolouredDL* copy, const char* path, const Recolor* colors) {
    if (copy->state == 0) {
        Gfx* source = ResourceMgr_LoadGfxByName(path);
        const Recolor* match = NULL;
        s32 i = 0;

        copy->state = 2;
        while (source != NULL && i < ARRAY_COUNT(copy->dl) - 1) {
            u8 opcode = (source[i].words.w0 >> 24) & 0xFF;
            copy->dl[i] = source[i];

            if (opcode == (u8)G_ENDDL) {
                copy->state = 1;
                break;
            }
            // These take two words, and the second one only holds an asset's name hash
            if (opcode == 0x20 || opcode == 0x31 || opcode == 0x32 || opcode == 0x33 || opcode == 0x35 ||
                opcode == 0x36) {
                i++;
                copy->dl[i] = source[i];
            } else if (opcode == (u8)G_SETPRIMCOLOR) {
                const Recolor* c;
                match = NULL;
                for (c = colors; c->from != 0; c++) {
                    if ((u32)source[i].words.w1 == c->from) {
                        match = c;
                        copy->dl[i].words.w1 = c->prim;
                        break;
                    }
                }
            } else if (opcode == (u8)G_SETENVCOLOR && match != NULL) {
                copy->dl[i].words.w1 = match->env;
            }
            i++;
        }
    }
    return copy->state == 1 ? copy->dl : (Gfx*)path;
}

typedef struct {
    Gfx* dl;
    f32 scale;
} ItemModel;

static void DrawModel(PlayState* play, Gfx* dl, f32 scale) {
    OPEN_DISPS(play->state.gfxCtx);

    Matrix_Push();
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_MODELVIEW | G_MTX_LOAD);
    gSPDisplayList(POLY_OPA_DISP++, dl);
    Matrix_Pop();

    CLOSE_DISPS(play->state.gfxCtx);
}

void VeteranItems_Draw(PlayState* play, s32 item) {
    switch (item) {
        case VETERAN_ITEM_PEGASUS_BOOTS:
            DrawModel(play, Recolour(&sBootsDL, gGiHoverBootsDL, sBootColors), 1.0f);
            break;
        case VETERAN_ITEM_BOOMERANG:
            DrawModel(play, Recolour(&sBoomerangDL, gGiBoomerangDL, sBoomerangColors), 1.0f);
            break;
        case VETERAN_ITEM_GERUDO_KEY:
            DrawModel(play, Recolour(&sKeyDL, gGiSmallKeyDL, sKeyColors), 1.0f);
            break;
        case VETERAN_ITEM_HORSESHOES:
            DrawModel(play, sItemHorseshoesDL, ITEM_HORSESHOES_SCALE);
            break;
        case VETERAN_ITEM_STAR_METAL:
            DrawModel(play, sItemStarMetalDL, ITEM_STARMETAL_SCALE);
            break;
        case VETERAN_ITEM_CODEX:
            DrawModel(play, sItemCodexDL, ITEM_CODEX_SCALE);
            break;
        case VETERAN_ITEM_REFORGED_SWORD:
            DrawModel(play, sItemSwordDL, ITEM_SWORD_SCALE);
            break;
        case VETERAN_ITEM_WHETSTONE:
            DrawModel(play, sItemWhetstoneDL, ITEM_WHETSTONE_SCALE);
            break;
        case VETERAN_ITEM_GORON_CHARM:
            DrawModel(play, sItemGoronCharmDL, ITEM_GORONCHARM_SCALE);
            break;
        case VETERAN_ITEM_FOX_CHARM:
            DrawModel(play, sItemFoxCharmDL, ITEM_FOXCHARM_SCALE);
            break;
        case VETERAN_ITEM_HERO_MASK:
        case VETERAN_ITEM_STONE_MASK:
            VeteranMasks_DrawHeld(play, item == VETERAN_ITEM_HERO_MASK);
            break;
    }
}
