// The Graveyard changes: a pair of cenotaphs only Hover Boots reach, a block of time that hides a crawl hole at the
// foot of the ledge, and the little cave behind it where a boomerang wakes the Magic Boomerang's chest.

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

typedef enum { PROP_CENOTAPH, PROP_TIMEBLOCK, PROP_TARGET, PROP_CENOTAPH_TWIN, PROP_CRAWLHOLE } PropType;

typedef struct {
    DynaPolyActor dyna;
    ColliderCylinder collider;
    s16 timer;     // time block: frames left to fade; target: frames of spin
    s16 lastSong;  // time block: the song heard on the last frame
    s16 songTimer; // time block: frames until the song has finished playing back
    u8 listening;  // time block: the ocarina is out for us
    u8 struck;     // target: hit during this visit; cenotaph: heart piece already set out
} VeteranProp;

#define GRAVEYARD_ROOM 1
#define CENOTAPH_HEART_PARAMS ((0x19 << 8) | ITEM00_HEART_PIECE)
#define TIMEBLOCK_SCALE 0.6f
#define CAVE_CHEST_PARAMS ((ENBOX_TYPE_BIG_DEFAULT << 12) | (GI_RUPEE_GREEN << 5) | 0x1B)
// Turns a prop to face east, out from the foot of the ledge where the bean crate sits
#define LEDGE_WALL_YAW 0x4000
// The block is only a slab in the face of the wall, so it is no step up to the ledge
#define TIMEBLOCK_DEPTH 0.1f

// A matching pair, out of line with the fence so that a jump from it falls short of either
static const Vec3f sCenotaphPos = { 690.0f, 180.0f, -200.0f };
static const Vec3f sCenotaphTwinPos = { 690.0f, 180.0f, 360.0f };
static const Vec3f sCrawlHolePos = { -800.0f, 120.0f, -420.0f };
// Just proud of the wall (x -800), covering the hole
static const Vec3f sTimeBlockPos = { -794.0f, 120.0f, -420.0f };
static const Vec3f sCaveExitPos = { -755.0f, 120.0f, -420.0f };
// In the small stone grave the crypt borrows: on the back wall, and where its own chest stands
static const Vec3f sTargetPos = { 0.0f, 90.0f, -396.0f };
static const Vec3f sCaveChestPos = { 2.0f, -20.0f, -315.0f };

static s16 sCaveChestYaw;
static u8 sSpawning;
// Set while Link is in the crypt, so the grave that lends its room is untouched on other visits
static u8 sInCrypt;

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
        case PROP_CENOTAPH_TWIN:
            Actor_SetScale(thisx, 1.0f);
            DynaPolyActor_Init(&this->dyna, DPM_UNK);
            this->dyna.bgId = DynaPoly_SetBgActor(play, &play->colCtx.dyna, thisx, &sCenotaphCol);
            break;
        case PROP_TIMEBLOCK:
            Actor_SetScale(thisx, TIMEBLOCK_SCALE);
            thisx->scale.z = TIMEBLOCK_DEPTH;
            // The game stops everything else while the ocarina plays
            thisx->flags |= ACTOR_FLAG_UPDATE_DURING_OCARINA;
            DynaPolyActor_Init(&this->dyna, DPM_UNK);
            CollisionHeader_GetVirtual((void*)gSongOfTimeBlockCol, &colHeader);
            this->dyna.bgId = DynaPoly_SetBgActor(play, &play->colCtx.dyna, thisx, colHeader);
            break;
        case PROP_CRAWLHOLE:
            Actor_SetScale(thisx, 1.0f);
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
    } else if (thisx->params != PROP_CRAWLHOLE) {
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
        thisx->scale.z = TIMEBLOCK_DEPTH * this->timer / 40.0f;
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

// The heart piece for grown Link, set out once per visit until it has been taken
static void UpdateCenotaph(VeteranProp* this, PlayState* play) {
    Actor* thisx = &this->dyna.actor;

    if (!this->struck && LINK_IS_ADULT && !Flags_GetCollectible(play, 0x19)) {
        Actor_Spawn(&play->actorCtx, play, ACTOR_EN_ITEM00, thisx->world.pos.x, thisx->world.pos.y + 202.0f,
                    thisx->world.pos.z, 0, 0, 0, CENOTAPH_HEART_PARAMS);
        this->struck = true;
    }
}

// Young Link can crawl in once the block of time is gone
static void UpdateCrawlHole(VeteranProp* this, PlayState* play) {
    Actor* thisx = &this->dyna.actor;
    Player* player = GET_PLAYER(play);
    s16 facing = player->actor.shape.rot.y - (s16)(LEDGE_WALL_YAW + 0x8000);

    if (LINK_IS_ADULT || !VeteranOverworld_GraveBlockCleared() || play->transitionTrigger != TRANS_TRIGGER_OFF ||
        Player_InCsMode(play) || thisx->xzDistToPlayer > 55.0f || fabsf(thisx->yDistToPlayer) > 20.0f ||
        ABS(facing) > 0x2000) {
        return;
    }

    player->stateFlags2 |= PLAYER_STATE2_DO_ACTION_ENTER;
    if (CHECK_BTN_ALL(play->state.input[0].press.button, BTN_A)) {
        // Remember this spot as a grotto does, so the crypt's way out brings Link back to the hole
        Play_SetupRespawnPoint(play, RESPAWN_MODE_RETURN, 0x0DFF);
        gSaveContext.respawn[RESPAWN_MODE_RETURN].pos = sCaveExitPos;
        gSaveContext.respawn[RESPAWN_MODE_RETURN].yaw = LEDGE_WALL_YAW;
        sInCrypt = true;
        play->nextEntranceIndex = ENTR_REDEAD_GRAVE_0;
        play->transitionType = TRANS_TYPE_FADE_BLACK;
        play->transitionTrigger = TRANS_TRIGGER_START;
        Sfx_PlaySfxCentered(NA_SE_OC_DOOR_OPEN);
    }
}

void VeteranProp_Update(Actor* thisx, PlayState* play) {
    VeteranProp* this = (VeteranProp*)thisx;

    if (thisx->params == PROP_TIMEBLOCK) {
        UpdateTimeBlock(this, play);
    } else if (thisx->params == PROP_TARGET) {
        UpdateTarget(this, play);
    } else if (thisx->params == PROP_CENOTAPH) {
        UpdateCenotaph(this, play);
    } else if (thisx->params == PROP_CRAWLHOLE) {
        UpdateCrawlHole(this, play);
    }
}

void VeteranProp_Draw(Actor* thisx, PlayState* play) {
    OPEN_DISPS(play->state.gfxCtx);

    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    if (thisx->params == PROP_TIMEBLOCK) {
        gDPSetPrimColor(POLY_OPA_DISP++, 0, 0, 100, 150, 200, 255);
        gSPDisplayList(POLY_OPA_DISP++, (Gfx*)gSongOfTimeBlockDL);
    } else if (thisx->params == PROP_CRAWLHOLE) {
        // Blended over the wall, so the mouth of the hole has no hard edge
        Gfx_SetupDL_25Xlu(play->state.gfxCtx);
        gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gDPPipeSync(POLY_XLU_DISP++);
        gDPSetCombineMode(POLY_XLU_DISP++, G_CC_SHADE, G_CC_SHADE);
        gDPSetRenderMode(POLY_XLU_DISP++, G_RM_AA_ZB_XLU_SURF, G_RM_AA_ZB_XLU_SURF2);
        gSPClearGeometryMode(POLY_XLU_DISP++, G_FOG | G_LIGHTING | G_CULL_BACK);
        gSPDisplayList(POLY_XLU_DISP++, sCrawlHoleDL);
        gDPPipeSync(POLY_XLU_DISP++);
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
        gSPDisplayList(POLY_OPA_DISP++, thisx->params == PROP_TARGET ? (Gfx*)sTargetDL : (Gfx*)sCenotaphDL);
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

// Our props share one actor type, filed under scenery. The game pauses scenery while Link plays the ocarina and reads
// prompts set after his own update, so the block and hole are moved to where such actors are kept.
static void SpawnProp(PlayState* play, const Vec3f* pos, s16 yaw, PropType type) {
    u8 category = ACTORCAT_BG;
    Actor* actor;

    if (type == PROP_TARGET) {
        category = ACTORCAT_SWITCH;
    } else if (type == PROP_TIMEBLOCK || type == PROP_CRAWLHOLE) {
        category = ACTORCAT_ITEMACTION;
    }
    if (FindProp(play, category, gVeteranPropActorId, type) != NULL) {
        return;
    }
    actor = Spawn(play, gVeteranPropActorId, pos, yaw, type);
    if (actor != NULL && category != ACTORCAT_BG) {
        Actor_ChangeCategory(play, &play->actorCtx, actor, category);
    }
}

s32 VeteranGrave_IsSpawning(void) {
    return sSpawning;
}

s32 VeteranGrave_IsCave(PlayState* play) {
    return sInCrypt && play->sceneNum == SCENE_REDEAD_GRAVE;
}

s32 VeteranGrave_IsCaveChest(PlayState* play, Actor* actor) {
    return VeteranGrave_IsCave(play) && actor->id == ACTOR_EN_BOX && actor->params == CAVE_CHEST_PARAMS;
}

void VeteranGrave_TakeCaveChest(Actor* chest) {
    sCaveChestYaw = chest->shape.rot.y;
    Actor_Kill(chest);
}

// The borrowed grave's way out leads to its own headstone; send Link back to the crawl hole instead
static void UpdateCryptExit(PlayState* play) {
    if (sInCrypt && play->sceneNum == SCENE_REDEAD_GRAVE && play->transitionTrigger != TRANS_TRIGGER_OFF &&
        gEntranceTable[play->nextEntranceIndex].scene == SCENE_GRAVEYARD) {
        gSaveContext.respawnFlag = 2;
        play->nextEntranceIndex = gSaveContext.respawn[RESPAWN_MODE_RETURN].entranceIndex;
        play->transitionType = TRANS_TYPE_FADE_BLACK;
    }
}

// Forget the crypt only on arriving somewhere else. The game goes on updating the old scene for a frame after a fade
// has finished, so that is too early to decide.
void VeteranGrave_OnSceneInit(s16 sceneNum) {
    if (sceneNum != SCENE_REDEAD_GRAVE) {
        sInCrypt = false;
    }
}

void VeteranGrave_Update(PlayState* play) {
    UpdateCryptExit(play);
    if (play->roomCtx.status != 0 || play->csCtx.state != CS_STATE_IDLE) {
        return;
    }

    if (play->sceneNum == SCENE_GRAVEYARD && play->roomCtx.curRoom.num == GRAVEYARD_ROOM) {
        SpawnProp(play, &sCenotaphPos, 0, PROP_CENOTAPH);
        SpawnProp(play, &sCenotaphTwinPos, (s16)0x8000, PROP_CENOTAPH_TWIN);
        SpawnProp(play, &sCrawlHolePos, LEDGE_WALL_YAW, PROP_CRAWLHOLE);
        if (!VeteranOverworld_GraveBlockCleared()) {
            SpawnProp(play, &sTimeBlockPos, LEDGE_WALL_YAW, PROP_TIMEBLOCK);
        }
        return;
    }

    if (VeteranGrave_IsCave(play) && play->roomCtx.curRoom.num == 0) {
        VeteranProp* target;

        SpawnProp(play, &sTargetPos, 0, PROP_TARGET);
        target = (VeteranProp*)FindProp(play, ACTORCAT_SWITCH, gVeteranPropActorId, PROP_TARGET);
        // Once found, the chest stays where it is, open
        if (target != NULL && (target->struck || VeteranOverworld_HasMagicBoomerang()) &&
            FindProp(play, ACTORCAT_CHEST, ACTOR_EN_BOX, CAVE_CHEST_PARAMS) == NULL) {
            Spawn(play, ACTOR_EN_BOX, &sCaveChestPos, sCaveChestYaw, CAVE_CHEST_PARAMS);
        }
    }
}
