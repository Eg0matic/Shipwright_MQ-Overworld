// The Ice Arrows quest: a sunken tablet in Lake Hylia, a plaque behind a false wall in Kakariko,
// and a shot at the midnight moon from Zora's Fountain.
#include "soh/Enhancements/VeteranIce.h"
#include "soh/ResourceManagerHelpers.h"
#include "functions.h"
#include "macros.h"
#include "variables.h"
extern PlayState* gPlayState;
#include "src/overlays/actors/ovl_En_Box/z_en_box.h"

#include "VeteranIceModel.h"
#include "VeteranIceWall.h"

typedef enum {
    ICE_TABLET,
    ICE_ALCOVE,
    ICE_PLAQUE,
    ICE_MOON_MARK,
} IcePropType;

typedef struct {
    DynaPolyActor dyna;
    ColliderCylinder collider;
    u8 listening;
    s16 lastSong;
    s16 songTimer;
} VeteranIce;

s16 gVeteranIceActorId = -1;
static s32 sSpawning = false;

// At the foot of the last pillar's mound below the way in from Zora's Domain, its back to the stone, facing
// whoever comes from the shortcut. Ruto's Letter lies on the far side of the same mound.
static const Vec3f sTabletPos = { -1036.0f, -1478.0f, 4102.0f };
// Inside the windmill's east wall, on the high ground behind it. Nothing shows from outside.
static const Vec3f sAlcovePos = { 1600.0f, 521.0f, 520.0f };
static const Vec3f sPlaquePos = { 1533.0f, 521.0f, 520.0f };
// The end of the ledge where Jabu-Jabu used to be fed
static const Vec3f sMarkPos = { -1540.0f, 52.0f, -48.0f };
static const Vec3f sChestPos = { -1650.0f, 52.0f, -48.0f };

#define PLAQUE_YAW ((s16)0x4000)
#define CHEST_YAW ((s16)0xC000)
#define ICE_CHEST_FLAG 0x1E
#define ICE_CHEST_PARAMS ((ENBOX_TYPE_BIG_DEFAULT << 12) | (GI_ARROW_ICE << 5) | ICE_CHEST_FLAG)
#define MARK_RADIUS 60.0f
// How close to the middle of the moon the aim has to be, as the cosine of 7 degrees
#define MOON_AIM_COS 0.9925f

static ColliderCylinderInit sTabletColliderInit = {
    { COLTYPE_NONE, AT_NONE, AC_NONE, OC1_ON | OC1_TYPE_PLAYER, OC2_TYPE_1, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0, 0, 0 }, { 0, 0, 0 }, TOUCH_NONE, BUMP_NONE, OCELEM_ON },
    { 30, 90, 0, { 0, 0, 0 } },
};

s32 VeteranIce_InstanceSize(void) {
    return sizeof(VeteranIce);
}

void VeteranIce_Init(Actor* thisx, PlayState* play) {
    VeteranIce* this = (VeteranIce*)thisx;

    this->listening = false;
    this->lastSong = 0xFF;
    this->songTimer = 0;
    Actor_SetScale(thisx, 1.0f);
    switch (thisx->params) {
        case ICE_TABLET:
            thisx->textId = VETERAN_TEXT_TABLET;
            Actor_SetFocus(thisx, 50.0f);
            Collider_InitCylinder(play, &this->collider);
            Collider_SetCylinder(play, &this->collider, thisx, &sTabletColliderInit);
            break;
        case ICE_ALCOVE:
            DynaPolyActor_Init(&this->dyna, DPM_UNK);
            this->dyna.bgId = DynaPoly_SetBgActor(play, &play->colCtx.dyna, thisx, &sIceAlcoveCol);
            break;
        case ICE_PLAQUE:
            thisx->textId = VETERAN_TEXT_PLAQUE;
            Actor_SetFocus(thisx, 40.0f);
            break;
        default:
            // The game stops everything else while the ocarina plays
            thisx->flags |= ACTOR_FLAG_UPDATE_DURING_OCARINA;
            break;
    }
}

void VeteranIce_Destroy(Actor* thisx, PlayState* play) {
    VeteranIce* this = (VeteranIce*)thisx;

    if (thisx->params == ICE_TABLET) {
        Collider_DestroyCylinder(play, &this->collider);
    } else if (thisx->params == ICE_ALCOVE) {
        DynaPoly_DeleteBgActor(play, &play->colCtx.dyna, this->dyna.bgId);
    }
}

// Read like a sign. The words depend on the quest and are written as the box opens.
static void UpdateReading(Actor* thisx, PlayState* play, f32 range) {
    if (Actor_ProcessTalkRequest(thisx, play)) {
        return;
    }
    if (thisx->xzDistToPlayer < range && fabsf(thisx->yDistToPlayer) < 40.0f) {
        Actor_OfferTalk(thisx, play, range);
    }
}

// Zelda's Lullaby on the mark brings midnight, since time stands still at the fountain
static void UpdateMoonMark(VeteranIce* this, PlayState* play) {
    Actor* thisx = &this->dyna.actor;
    Player* player = GET_PLAYER(play);
    s16 song = play->msgCtx.lastPlayedSong;
    s16 previousSong = this->lastSong;

    this->lastSong = song;
    if (!LINK_IS_ADULT || VeteranOverworld_IceStage() != 2) {
        return;
    }

    if (!this->listening) {
        if (thisx->xzDistToPlayer < MARK_RADIUS) {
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
    if (song == OCARINA_SONG_LULLABY) {
        // 254 is the value while the played song is still being checked
        if (previousSong == 254) {
            this->songTimer = 110;
        } else if (this->songTimer > 0 && --this->songTimer == 0) {
            this->listening = false;
            gSaveContext.dayTime = gSaveContext.skyboxTime = 0;
            Sfx_PlaySfxCentered(NA_SE_SY_TRE_BOX_APPEAR);
            VeteranOverworld_Notify("The sky turns. The moon stands high above the fountain.");
        }
    }
}

void VeteranIce_UpdateActor(Actor* thisx, PlayState* play) {
    VeteranIce* this = (VeteranIce*)thisx;

    switch (thisx->params) {
        case ICE_TABLET:
            UpdateReading(thisx, play, 70.0f);
            Collider_UpdateCylinder(thisx, &this->collider);
            CollisionCheck_SetOC(play, &play->colChkCtx, &this->collider.base);
            break;
        case ICE_PLAQUE:
            UpdateReading(thisx, play, 55.0f);
            break;
        case ICE_MOON_MARK:
            UpdateMoonMark(this, play);
            break;
        default:
            break;
    }
}

// The alcove's inside and the tablet are seen from both sides
static void DrawStone(PlayState* play, Gfx* dList, s32 oneSided) {
    OPEN_DISPS(play->state.gfxCtx);

    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gDPPipeSync(POLY_OPA_DISP++);
    gDPSetTextureLUT(POLY_OPA_DISP++, G_TT_NONE);
    gSPTexture(POLY_OPA_DISP++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    // Grain under the light, tinted by each part's own colour, then fog
    gDPSetCombineLERP(POLY_OPA_DISP++, TEXEL0, 0, SHADE, 0, 0, 0, 0, 1, COMBINED, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED);
    gSPSetGeometryMode(POLY_OPA_DISP++, G_LIGHTING | G_SHADING_SMOOTH);
    if (oneSided) {
        gSPSetGeometryMode(POLY_OPA_DISP++, G_CULL_BACK);
    } else {
        gSPClearGeometryMode(POLY_OPA_DISP++, G_CULL_BACK);
    }
    gSPDisplayList(POLY_OPA_DISP++, dList);
    gDPPipeSync(POLY_OPA_DISP++);
    gSPSetGeometryMode(POLY_OPA_DISP++, G_CULL_BACK);

    CLOSE_DISPS(play->state.gfxCtx);
}

void VeteranIce_Draw(Actor* thisx, PlayState* play) {
    switch (thisx->params) {
        case ICE_TABLET:
            DrawStone(play, sIceTabletDL, false);
            break;
        case ICE_ALCOVE:
            DrawStone(play, sIceNookDL, false);
            break;
        case ICE_PLAQUE:
            DrawStone(play, sIcePlaqueDL, false);
            break;
        default:
            if (LINK_IS_ADULT && play->actorCtx.lensActive && VeteranOverworld_IceStage() == 2) {
                OPEN_DISPS(play->state.gfxCtx);

                Gfx_SetupDL_25Xlu(play->state.gfxCtx);
                gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx),
                          G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
                gDPPipeSync(POLY_XLU_DISP++);
                gDPSetCombineMode(POLY_XLU_DISP++, G_CC_SHADE, G_CC_SHADE);
                gDPSetRenderMode(POLY_XLU_DISP++, G_RM_AA_ZB_XLU_DECAL, G_RM_AA_ZB_XLU_DECAL2);
                gSPClearGeometryMode(POLY_XLU_DISP++, G_FOG | G_LIGHTING | G_CULL_BACK);
                gSPDisplayList(POLY_XLU_DISP++, sIceMoonDL);
                gDPPipeSync(POLY_XLU_DISP++);

                CLOSE_DISPS(play->state.gfxCtx);
            }
            break;
    }
}

// The windmill's east wall is two triangles of the room's model, drawn by one command. That command is swapped for
// our own copy of the wall, identical to look at, whose doorway can be left out.
#define ICE_WALL_COMMAND 84
// The game's vertices for the wall and the triangles drawn after it, 20 into its file, 32 of them
#define ICE_WALL_VERTICES "__OTR__scenes/shared/spot01_scene/spot01_room_0Vtx_009220"
#define ICE_WALL_PATCH "veteranAlcove"

static const char* sWallLists[] = {
    "__OTR__scenes/shared/spot01_scene/spot01_room_0DL_009A70",
    "__OTR__scenes/shared/spot01_scene/spot01_room_0Set_000570DL_009A70",
    "__OTR__scenes/shared/spot01_scene/spot01_room_0Set_000900DL_009A70",
    "__OTR__scenes/shared/spot01_scene/spot01_room_0Set_000C40DL_009A70",
    "__OTR__scenes/shared/spot01_scene/spot01_room_0Set_000FC0DL_009A70",
    "__OTR__scenes/shared/spot01_scene/spot01_room_0Set_0011F0DL_009A70",
    "__OTR__scenes/shared/spot01_scene/spot01_room_0Set_001390DL_009A70",
    "__OTR__scenes/shared/spot01_scene/spot01_room_0Set_001480DL_009A70",
    "__OTR__scenes/shared/spot01_scene/spot01_room_0Set_001630DL_009A70",
};

static s32 sWallPatched = false;
static CollisionHeader* sWallCollision = NULL;

// Lets Link and the camera through the game's own wall, or puts it back. Ours stands in for it around the doorway.
static void SetWallSolid(CollisionHeader* collision, s32 solid) {
    s32 i;
    s32 j;

    for (i = 0; i < collision->numPolygons; i++) {
        CollisionPoly* poly = &collision->polyList[i];

        for (j = 0; j < 3; j++) {
            Vec3s* vertex = &collision->vtxList[poly->vtxData[j] & 0x1FFF];

            if (vertex->x != 1600 || vertex->y > 622) {
                break;
            }
        }
        if (j == 3) {
            if (solid) {
                poly->flags_vIA = (u16)(poly->flags_vIA & 0x9FFF);
            } else {
                poly->flags_vIA = (u16)(poly->flags_vIA | 0x6000);
            }
        }
    }
}

static void OpenWall(PlayState* play) {
    static Gfx doorStart;
    static s32 doorSaved = false;
    s32 i;

    if (!sWallPatched) {
        Vtx* vertices = ResourceMgr_LoadVtxByName(ICE_WALL_VERTICES);
        Gfx call = gsSPDisplayList(sWallDL);
        Gfx restore = gsSPVertex(vertices + 20, 32, 0);

        if (vertices == NULL) {
            return;
        }
        sWallDL[ARRAY_COUNT(sWallDL) - 2] = restore;
        for (i = 0; i < ARRAY_COUNT(sWallLists); i++) {
            ResourceMgr_PatchGfxByName(sWallLists[i], ICE_WALL_PATCH, ICE_WALL_COMMAND, call);
        }
        sWallPatched = true;
    }
    sWallCollision = play->colCtx.colHeader;
    SetWallSolid(sWallCollision, false);

    // The Lens of Truth looks straight through the false part of the wall
    if (!doorSaved) {
        doorStart = sWallDoorDL[0];
        doorSaved = true;
    }
    if (play->actorCtx.lensActive) {
        Gfx end = gsSPEndDisplayList();

        sWallDoorDL[0] = end;
    } else {
        sWallDoorDL[0] = doorStart;
    }
}

void VeteranIce_CloseWall(void) {
    s32 i;

    if (!sWallPatched) {
        return;
    }
    for (i = 0; i < ARRAY_COUNT(sWallLists); i++) {
        ResourceMgr_UnpatchGfxByName(sWallLists[i], ICE_WALL_PATCH);
    }
    if (sWallCollision != NULL) {
        SetWallSolid(sWallCollision, true);
    }
    sWallPatched = false;
}

static Actor* Find(PlayState* play, u8 category, s16 id, s16 params) {
    Actor* actor = play->actorCtx.actorLists[category].head;

    while (actor != NULL && (actor->id != id || actor->params != params)) {
        actor = actor->next;
    }
    return actor;
}

// Talk and ocarina prompts must be set after the player's own update, so those props are moved accordingly
static void SpawnProp(PlayState* play, const Vec3f* pos, s16 yaw, IcePropType type) {
    u8 category = type == ICE_ALCOVE ? ACTORCAT_BG : ACTORCAT_ITEMACTION;
    Actor* actor;

    if (Find(play, category, gVeteranIceActorId, type) != NULL) {
        return;
    }
    actor = Actor_Spawn(&play->actorCtx, play, gVeteranIceActorId, pos->x, pos->y, pos->z, 0, yaw, 0, type);
    if (actor != NULL && category != ACTORCAT_BG) {
        Actor_ChangeCategory(play, &play->actorCtx, actor, category);
    }
}

// The direction in which the moon is drawn
static Vec3f MoonDirection(PlayState* play) {
    Vec3f dir = { -play->envCtx.sunPos.x, -play->envCtx.sunPos.y, -play->envCtx.sunPos.z };
    f32 length = sqrtf(SQ(dir.x) + SQ(dir.y) + SQ(dir.z));

    if (length > 1.0f) {
        dir.x /= length;
        dir.y /= length;
        dir.z /= length;
    }
    return dir;
}

s32 VeteranIce_OnMoonMark(void) {
    Player* player;

    if (gPlayState == NULL || VeteranOverworld_IceStage() != 2 || !LINK_IS_ADULT ||
        gPlayState->sceneNum != SCENE_ZORAS_FOUNTAIN) {
        return false;
    }
    player = GET_PLAYER(gPlayState);
    return SQ(player->actor.world.pos.x - sMarkPos.x) + SQ(player->actor.world.pos.z - sMarkPos.z) < SQ(MARK_RADIUS);
}

// An arrow loosed from the mark, aimed at the moon while it stands high
static void WatchForShot(PlayState* play) {
    static Actor* sNocked = NULL;
    static s16 sAimPitch;
    static s16 sAimYaw;
    Player* player = GET_PLAYER(play);
    Actor* arrow;
    Vec3f moon;
    f32 aimDot;

    if (player->heldActor != NULL && player->heldActor->id == ACTOR_EN_ARROW) {
        sNocked = player->heldActor;
        sAimPitch = player->actor.focus.rot.x;
        sAimYaw = player->actor.focus.rot.y;
        return;
    }
    if (sNocked == NULL) {
        return;
    }
    arrow = play->actorCtx.actorLists[ACTORCAT_ITEMACTION].head;
    while (arrow != NULL && arrow != sNocked) {
        arrow = arrow->next;
    }
    sNocked = NULL;
    // Put away rather than shot
    if (arrow == NULL || arrow->id != ACTOR_EN_ARROW || arrow->parent != NULL || !VeteranIce_OnMoonMark()) {
        return;
    }

    moon = MoonDirection(play);
    aimDot = Math_SinS(sAimYaw) * Math_CosS(sAimPitch) * moon.x - Math_SinS(sAimPitch) * moon.y +
             Math_CosS(sAimYaw) * Math_CosS(sAimPitch) * moon.z;
    if (moon.y > 0.9f && aimDot > MOON_AIM_COS) {
        VeteranOverworld_SetIceStage(3);
        Sfx_PlaySfxCentered(NA_SE_SY_CORRECT_CHIME);
        VeteranOverworld_Notify("Your arrow climbs into the moonlight. Something settles onto the platform nearby.");
    }
}

static void UpdateReward(PlayState* play) {
    Actor* chest;

    if (!LINK_IS_ADULT || VeteranOverworld_IceStage() < 3 ||
        Find(play, ACTORCAT_CHEST, ACTOR_EN_BOX, ICE_CHEST_PARAMS) != NULL) {
        return;
    }
    // Once opened it is left as an empty chest on later visits
    sSpawning = true;
    chest = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOX, sChestPos.x, sChestPos.y, sChestPos.z, 0, CHEST_YAW, 0,
                        ICE_CHEST_PARAMS);
    sSpawning = false;
    if (chest != NULL) {
        Sfx_PlaySfxCentered(NA_SE_SY_TRE_BOX_APPEAR);
    }
}

s32 VeteranIce_IsSpawning(void) {
    return sSpawning;
}

void VeteranIce_Update(PlayState* play) {
    if (play->roomCtx.status != 0 || play->csCtx.state != CS_STATE_IDLE) {
        return;
    }

    switch (play->sceneNum) {
        case SCENE_LAKE_HYLIA:
            SpawnProp(play, &sTabletPos, (s16)0x8000, ICE_TABLET);
            break;
        case SCENE_KAKARIKO_VILLAGE:
            OpenWall(play);
            SpawnProp(play, &sAlcovePos, 0, ICE_ALCOVE);
            SpawnProp(play, &sPlaquePos, PLAQUE_YAW, ICE_PLAQUE);
            break;
        case SCENE_ZORAS_FOUNTAIN:
            SpawnProp(play, &sMarkPos, 0, ICE_MOON_MARK);
            WatchForShot(play);
            UpdateReward(play);
            break;
        default:
            break;
    }
}
