// The Graveyard changes: a cenotaph only Hover Boots reach, a block of time that hides a hole under the ledge, and
// the little cave below it where a boomerang wakes the Magic Boomerang's chest.

#include "functions.h"
#include "macros.h"
#include "variables.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/VeteranGrave.h"
#include "soh/Enhancements/VeteranOverworld.h"
#include "soh/Enhancements/VeteranGraveModel.h"
#include "objects/object_timeblock/object_timeblock.h"
#include "src/overlays/actors/ovl_En_Box/z_en_box.h"

s16 gVeteranPropActorId = -1;

typedef enum { PROP_CENOTAPH, PROP_TIMEBLOCK, PROP_TARGET } PropType;

typedef struct {
    DynaPolyActor dyna;
    ColliderCylinder collider;
    s16 timer;     // time block: frames left to fade; target: frames of spin
    s16 lastSong;  // time block: the song heard on the last frame
    s16 songTimer; // time block: frames until the song has finished playing back
    u8 listening;  // time block: the ocarina is out for us
    u8 struck;     // target: hit during this visit
} VeteranProp;

#define GRAVEYARD_ROOM 1
#define CENOTAPH_HEART_PARAMS ((0x19 << 8) | ITEM00_HEART_PIECE)
#define TIMEBLOCK_SCALE 0.6f
// A grotto value no vanilla hole uses, so the cave can be told apart from other visits to the same room
#define CAVE_HOLE_PARAMS 0x00FD
#define CAVE_CHEST_PARAMS ((ENBOX_TYPE_BIG_DEFAULT << 12) | (GI_RUPEE_GREEN << 5) | 0x1B)

// The fence's west face is at x 936, so the cap's edge stands 182 units clear of it
static const Vec3f sCenotaphPos = { 714.0f, 180.0f, -60.0f };
static const Vec3f sTimeBlockPos = { -760.0f, 120.0f, -460.0f };
static const Vec3f sTargetPos = { 20.0f, 70.0f, -520.0f };
static const Vec3f sCaveChestPos = { 95.0f, -60.0f, -314.0f };

static s16 sCaveChestYaw;
static u8 sSpawning;

static ColliderCylinderInit sTargetColliderInit = {
    { COLTYPE_NONE, AT_NONE, AC_ON | AC_TYPE_PLAYER, OC1_NONE, OC2_TYPE_2, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0x00000000, 0x00, 0x00 }, { DMG_BOOMERANG, 0x00, 0x00 }, TOUCH_NONE, BUMP_ON, OCELEM_NONE },
    { 24, 48, -24, { 0, 0, 0 } },
};

s32 VeteranProp_InstanceSize(void) {
    return sizeof(VeteranProp);
}

void VeteranProp_Init(Actor* thisx, PlayState* play) {
    VeteranProp* this = (VeteranProp*)thisx;
    CollisionHeader* colHeader = NULL;

    this->timer = 0;
    this->listening = false;
    this->struck = false;
    this->lastSong = 0xFF;
    this->songTimer = 0;

    switch (thisx->params) {
        case PROP_CENOTAPH:
            Actor_SetScale(thisx, 1.0f);
            DynaPolyActor_Init(&this->dyna, DPM_UNK);
            this->dyna.bgId = DynaPoly_SetBgActor(play, &play->colCtx.dyna, thisx, &sCenotaphCol);
            break;
        case PROP_TIMEBLOCK:
            Actor_SetScale(thisx, TIMEBLOCK_SCALE);
            DynaPolyActor_Init(&this->dyna, DPM_UNK);
            CollisionHeader_GetVirtual((void*)gSongOfTimeBlockCol, &colHeader);
            this->dyna.bgId = DynaPoly_SetBgActor(play, &play->colCtx.dyna, thisx, colHeader);
            break;
        default:
            Actor_SetScale(thisx, 1.0f);
            Collider_InitCylinder(play, &this->collider);
            Collider_SetCylinder(play, &this->collider, thisx, &sTargetColliderInit);
            // Targetable, so a Z-targeted boomerang flies up to it
            thisx->flags |= ACTOR_FLAG_ATTENTION_ENABLED;
            thisx->targetMode = 3;
            Actor_SetFocus(thisx, 0.0f);
            break;
    }
}

void VeteranProp_Destroy(Actor* thisx, PlayState* play) {
    VeteranProp* this = (VeteranProp*)thisx;

    if (thisx->params == PROP_TARGET) {
        Collider_DestroyCylinder(play, &this->collider);
    } else {
        DynaPoly_DeleteBgActor(play, &play->colCtx.dyna, this->dyna.bgId);
    }
}

// Heard the same way as a vanilla block of time, but only a grown Link can move it
static void UpdateTimeBlock(VeteranProp* this, PlayState* play) {
    Actor* thisx = &this->dyna.actor;
    Player* player = GET_PLAYER(play);
    s16 song = play->msgCtx.lastPlayedSong;
    s16 previousSong = this->lastSong;

    this->lastSong = song;
    if (this->timer > 0) {
        this->timer--;
        Actor_SetScale(thisx, TIMEBLOCK_SCALE * this->timer / 40.0f);
        if (this->timer == 0) {
            Sfx_PlaySfxCentered(NA_SE_SY_CORRECT_CHIME);
            Actor_Kill(thisx);
        }
        return;
    }
    if (!LINK_IS_ADULT) {
        return;
    }

    if (!this->listening) {
        if (thisx->xzDistToPlayer < 120.0f) {
            if (player->stateFlags2 & PLAYER_STATE2_ATTEMPT_PLAY_FOR_ACTOR) {
                func_8010BD58(play, OCARINA_ACTION_FREE_PLAY);
                this->listening = true;
                this->songTimer = 0;
            } else {
                player->stateFlags2 |= PLAYER_STATE2_NEAR_OCARINA_ACTOR;
            }
        }
        return;
    }

    if (play->msgCtx.ocarinaMode == OCARINA_MODE_04) {
        this->listening = false;
    }
    if (song == OCARINA_SONG_TIME) {
        // 254 is the value while the played song is still being checked
        if (previousSong == 254) {
            this->songTimer = 110;
        } else if (this->songTimer > 0 && --this->songTimer == 0) {
            this->listening = false;
            VeteranOverworld_ClearGraveBlock();
            func_8003EBF8(play, &play->colCtx.dyna, this->dyna.bgId);
            Sfx_PlaySfxCentered(NA_SE_SY_TRE_BOX_APPEAR);
            this->timer = 40;
        }
    }
}

static void UpdateTarget(VeteranProp* this, PlayState* play) {
    Actor* thisx = &this->dyna.actor;

    if (this->timer > 0) {
        this->timer--;
        thisx->shape.rot.y += 0x1000;
    } else {
        thisx->shape.rot.y = 0;
    }
    if (this->collider.base.acFlags & AC_HIT) {
        this->collider.base.acFlags &= ~AC_HIT;
        if (!this->struck) {
            this->struck = true;
            this->timer = 32;
            Sfx_PlaySfxCentered(NA_SE_SY_CORRECT_CHIME);
        }
    }
    Collider_UpdateCylinder(thisx, &this->collider);
    CollisionCheck_SetAC(play, &play->colChkCtx, &this->collider.base);
}

void VeteranProp_Update(Actor* thisx, PlayState* play) {
    VeteranProp* this = (VeteranProp*)thisx;

    if (thisx->params == PROP_TIMEBLOCK) {
        UpdateTimeBlock(this, play);
    } else if (thisx->params == PROP_TARGET) {
        UpdateTarget(this, play);
    }
}

void VeteranProp_Draw(Actor* thisx, PlayState* play) {
    OPEN_DISPS(play->state.gfxCtx);

    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    if (thisx->params == PROP_TIMEBLOCK) {
        gDPSetPrimColor(POLY_OPA_DISP++, 0, 0, 100, 150, 200, 255);
        gSPDisplayList(POLY_OPA_DISP++, (Gfx*)gSongOfTimeBlockDL);
    } else {
        gDPPipeSync(POLY_OPA_DISP++);
        gDPSetTextureLUT(POLY_OPA_DISP++, G_TT_NONE);
        gSPTexture(POLY_OPA_DISP++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
        gDPLoadTextureBlock(POLY_OPA_DISP++, sStoneTex, G_IM_FMT_RGBA, G_IM_SIZ_16b, 32, 32, 0, G_TX_WRAP, G_TX_WRAP, 5,
                            5, G_TX_NOLOD, G_TX_NOLOD);
        // Stone grain under the light, tinted by each part's own colour, then fog
        gDPSetCombineLERP(POLY_OPA_DISP++, TEXEL0, 0, SHADE, 0, 0, 0, 0, 1, COMBINED, 0, PRIMITIVE, 0, 0, 0, 0,
                          COMBINED);
        gSPSetGeometryMode(POLY_OPA_DISP++, G_LIGHTING | G_SHADING_SMOOTH);
        gSPDisplayList(POLY_OPA_DISP++, thisx->params == PROP_CENOTAPH ? (Gfx*)sCenotaphDL : (Gfx*)sTargetDL);
        gDPPipeSync(POLY_OPA_DISP++);
    }

    CLOSE_DISPS(play->state.gfxCtx);
}

static Actor* FindProp(PlayState* play, u8 category, s16 id, s16 params) {
    Actor* actor = play->actorCtx.actorLists[category].head;

    while (actor != NULL && (actor->id != id || actor->params != params)) {
        actor = actor->next;
    }
    return actor;
}

static Actor* Spawn(PlayState* play, s16 id, const Vec3f* pos, s16 yaw, s16 params) {
    Actor* actor;

    sSpawning = true;
    actor = Actor_Spawn(&play->actorCtx, play, id, pos->x, pos->y, pos->z, 0, yaw, 0, params);
    sSpawning = false;
    return actor;
}

// Our props share one actor type, filed under scenery, so the target is moved where targeting looks
static void SpawnProp(PlayState* play, const Vec3f* pos, PropType type) {
    u8 category = type == PROP_TARGET ? ACTORCAT_SWITCH : ACTORCAT_BG;
    Actor* actor;

    if (FindProp(play, category, gVeteranPropActorId, type) != NULL) {
        return;
    }
    actor = Spawn(play, gVeteranPropActorId, pos, 0, type);
    if (actor != NULL && category != ACTORCAT_BG) {
        Actor_ChangeCategory(play, &play->actorCtx, actor, category);
    }
}

s32 VeteranGrave_IsSpawning(void) {
    return sSpawning;
}

s32 VeteranGrave_IsCave(PlayState* play) {
    return play->sceneNum == SCENE_GROTTOS && gSaveContext.respawn[RESPAWN_MODE_RETURN].data == CAVE_HOLE_PARAMS;
}

s32 VeteranGrave_IsCaveChest(PlayState* play, Actor* actor) {
    return VeteranGrave_IsCave(play) && actor->id == ACTOR_EN_BOX && actor->params == CAVE_CHEST_PARAMS;
}

void VeteranGrave_TakeCaveChest(Actor* chest) {
    sCaveChestYaw = chest->shape.rot.y;
    Actor_Kill(chest);
}

void VeteranGrave_Update(PlayState* play) {
    if (play->roomCtx.status != 0 || play->csCtx.state != CS_STATE_IDLE) {
        return;
    }

    if (play->sceneNum == SCENE_GRAVEYARD && play->roomCtx.curRoom.num == GRAVEYARD_ROOM) {
        SpawnProp(play, &sCenotaphPos, PROP_CENOTAPH);
        // The heart piece for grown Link, until it has been taken
        if (LINK_IS_ADULT && !Flags_GetCollectible(play, 0x19) &&
            FindProp(play, ACTORCAT_MISC, ACTOR_EN_ITEM00, CENOTAPH_HEART_PARAMS) == NULL) {
            Vec3f top = { sCenotaphPos.x, sCenotaphPos.y + 202.0f, sCenotaphPos.z };

            Spawn(play, ACTOR_EN_ITEM00, &top, 0, CENOTAPH_HEART_PARAMS);
        }
        if (!VeteranOverworld_GraveBlockCleared()) {
            SpawnProp(play, &sTimeBlockPos, PROP_TIMEBLOCK);
        } else if (!LINK_IS_ADULT && FindProp(play, ACTORCAT_ITEMACTION, ACTOR_DOOR_ANA, CAVE_HOLE_PARAMS) == NULL &&
                   FindProp(play, ACTORCAT_BG, gVeteranPropActorId, PROP_TIMEBLOCK) == NULL) {
            Spawn(play, ACTOR_DOOR_ANA, &sTimeBlockPos, 0, CAVE_HOLE_PARAMS);
        }
        return;
    }

    if (VeteranGrave_IsCave(play) && play->roomCtx.curRoom.num == 0) {
        VeteranProp* target;

        SpawnProp(play, &sTargetPos, PROP_TARGET);
        target = (VeteranProp*)FindProp(play, ACTORCAT_SWITCH, gVeteranPropActorId, PROP_TARGET);
        // Once found, the chest stays where it is, open
        if (target != NULL && (target->struck || VeteranOverworld_HasMagicBoomerang()) &&
            FindProp(play, ACTORCAT_CHEST, ACTOR_EN_BOX, CAVE_CHEST_PARAMS) == NULL) {
            Spawn(play, ACTOR_EN_BOX, &sCaveChestPos, sCaveChestYaw, CAVE_CHEST_PARAMS);
        }
    }
}
