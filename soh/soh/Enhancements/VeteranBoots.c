// The Pegasus Boots' wings. Link's own boots are part of his model, so only the wings are added.
#include "soh/Enhancements/VeteranBoots.h"
#include "functions.h"
#include "macros.h"
#include "variables.h"

#include "VeteranBootsModel.h"

MtxF gVeteranFootMtxF[2];

void VeteranBoots_PostLimbDraw(PlayState* play, s32 limbIndex, Gfx** dList, Vec3s* rot, void* arg) {
    if (limbIndex == PLAYER_LIMB_L_FOOT) {
        Matrix_Get(&gVeteranFootMtxF[0]);
    } else if (limbIndex == PLAYER_LIMB_R_FOOT) {
        Matrix_Get(&gVeteranFootMtxF[1]);
    }
}

void VeteranBoots_Draw(PlayState* play) {
    Gfx* wings[2];
    s32 i;

    wings[0] = LINK_IS_ADULT ? sWingAdultLeftDL : sWingChildLeftDL;
    wings[1] = LINK_IS_ADULT ? sWingAdultRightDL : sWingChildRightDL;

    OPEN_DISPS(play->state.gfxCtx);

    Matrix_Push();
    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    for (i = 0; i < 2; i++) {
        Matrix_Put(&gVeteranFootMtxF[i]);
        gSPMatrix(POLY_OPA_DISP++, Matrix_NewMtx(play->state.gfxCtx, (char*)__FILE__, __LINE__),
                  G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        // Flat colour, lit like the rest of Link, and seen from both sides
        gDPPipeSync(POLY_OPA_DISP++);
        gSPClearGeometryMode(POLY_OPA_DISP++, G_CULL_BOTH);
        gSPSetGeometryMode(POLY_OPA_DISP++, G_LIGHTING);
        gDPSetCombineLERP(POLY_OPA_DISP++, PRIMITIVE, 0, SHADE, 0, 0, 0, 0, PRIMITIVE, PRIMITIVE, 0, SHADE, 0, 0, 0, 0,
                          PRIMITIVE);
        gSPDisplayList(POLY_OPA_DISP++, wings[i]);
    }
    // Leave culling as the rest of the frame expects it
    gDPPipeSync(POLY_OPA_DISP++);
    gSPSetGeometryMode(POLY_OPA_DISP++, G_CULL_BACK);
    Matrix_Pop();

    CLOSE_DISPS(play->state.gfxCtx);
}
