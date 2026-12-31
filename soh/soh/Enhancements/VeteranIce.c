// The Ice Arrows quest: a sunken tablet in Lake Hylia, a plaque behind a false wall in Kakariko,
// and a shot at the midnight moon from Zora's Fountain.
#include "soh/Enhancements/VeteranIce.h"
#include "soh/ResourceManagerHelpers.h"
#include <math.h>
#include "functions.h"
#include "macros.h"
#include "variables.h"
extern PlayState* gPlayState;
#include "VeteranIceModel.h"
#include "VeteranIceWall.h"

typedef enum {
    ICE_TABLET,
    ICE_ALCOVE,
    ICE_PLAQUE,
    ICE_MOON_MARK,
    ICE_PRIZE,
} IcePropType;

typedef struct {
    DynaPolyActor dyna;
    ColliderCylinder collider;
    s16 fallTimer;
} VeteranIce;

s16 gVeteranIceActorId = -1;
// Set while the Sun's Song has the moon waiting in the gap, and between the shot and the arrows' fall
static s32 sMoonUp = false;
static s32 sFallPending = false;

// At the foot of the last pillar's mound below the way in from Zora's Domain, its back to the stone, facing
// whoever comes from the shortcut. Ruto's Letter lies on the far side of the same mound.
static const Vec3f sTabletPos = { -1036.0f, -1478.0f, 4102.0f };
// Inside the windmill's east wall, on the high ground behind it. Nothing shows from outside.
static const Vec3f sAlcovePos = { 1600.0f, 521.0f, 520.0f };
static const Vec3f sPlaquePos = { 1533.0f, 521.0f, 520.0f };
// The end of the ledge where Jabu-Jabu used to be fed
static const Vec3f sMarkPos = { -1540.0f, 52.0f, -48.0f };
// Due east of the mark, low in the gap between the cliffs: 16 degrees up
static const Vec3f sMoonDir = { 0.9611f, 0.2756f, 0.0168f };

#define PLAQUE_YAW ((s16)0x4000)
// Marks the arrows as taken, in the fountain's chest flags
#define ICE_PRIZE_FLAG 0x1E
#define ICE_FALL_FRAMES 60
// Two seconds between the shot and anything happening
#define ICE_FALL_DELAY 40
#define MARK_RADIUS 70.0f
// How close to the middle of the moon the aim has to be, as the cosine of 8 degrees
#define MOON_AIM_COS 0.99f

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

    this->fallTimer = 0;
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
        case ICE_MOON_MARK:
            sMoonUp = false;
            break;
        case ICE_PRIZE:
            this->fallTimer = sFallPending ? ICE_FALL_FRAMES + ICE_FALL_DELAY : 0;
            sFallPending = false;
            break;
        default:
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

// Falls from the moon to the mark, then waits to be picked up
static void UpdatePrize(VeteranIce* this, PlayState* play) {
    static Vec3f still = { 0.0f, 0.0f, 0.0f };
    static Color_RGBA8 white = { 255, 255, 255, 255 };
    static Color_RGBA8 blue = { 80, 180, 255, 255 };
    Actor* thisx = &this->dyna.actor;
    f32 distance = 0.0f;
    Vec3f spark;

    if (Actor_HasParent(thisx, play)) {
        Flags_SetTreasure(play, ICE_PRIZE_FLAG);
        Actor_Kill(thisx);
        return;
    }

    thisx->shape.rot.y += 0x500;
    if (this->fallTimer > 0) {
        this->fallTimer--;
        // Nothing shows while the arrow is still on its way up
        if (this->fallTimer > ICE_FALL_FRAMES) {
            return;
        }
        if (this->fallTimer == ICE_FALL_FRAMES) {
            Sfx_PlaySfxCentered(NA_SE_SY_CORRECT_CHIME);
            VeteranOverworld_Notify("Something falls from the moon towards you.");
        }
        distance = SQ(this->fallTimer / (f32)ICE_FALL_FRAMES) * 1500.0f;
        if (this->fallTimer == 0) {
            Sfx_PlaySfxCentered(NA_SE_SY_TRE_BOX_APPEAR);
        }
    }
    thisx->world.pos.x = sMarkPos.x + sMoonDir.x * distance;
    thisx->world.pos.y = sMarkPos.y + 30.0f + sMoonDir.y * distance;
    thisx->world.pos.z = sMarkPos.z + sMoonDir.z * distance;

    spark.x = thisx->world.pos.x + Rand_CenteredFloat(30.0f);
    spark.y = thisx->world.pos.y + Rand_CenteredFloat(30.0f);
    spark.z = thisx->world.pos.z + Rand_CenteredFloat(30.0f);
    EffectSsKiraKira_SpawnDispersed(play, &spark, &still, &still, &white, &blue, 2000, 16);

    if (this->fallTimer == 0) {
        Actor_OfferGetItem(thisx, play, GI_ARROW_ICE, 45.0f, 80.0f);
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
        case ICE_PRIZE:
            UpdatePrize(this, play);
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
            // Grown over in the seven years between
            if (LINK_IS_ADULT) {
                DrawStone(play, sIceVinesDL, false);
            }
            break;
        case ICE_PRIZE:
            if (((VeteranIce*)thisx)->fallTimer > ICE_FALL_FRAMES) {
                break;
            }
            OPEN_DISPS(play->state.gfxCtx);
            Matrix_Scale(0.5f, 0.5f, 0.5f, MTXMODE_APPLY);
            func_8002EBCC(thisx, play, 0);
            func_8002ED80(thisx, play, 0);
            GetItem_Draw(play, GID_ARROW_ICE);
            CLOSE_DISPS(play->state.gfxCtx);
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
#define ICE_WALL_COMMAND 83
// What that command holds in the game's own model
#define ICE_WALL_COMMAND_W0 0x06101214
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

        // Leave the wall alone, and solid, if the model is not the one expected
        if (vertices == NULL ||
            (u32)ResourceMgr_LoadGfxByName(sWallLists[0])[ICE_WALL_COMMAND].words.w0 != ICE_WALL_COMMAND_W0) {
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

static s32 OnMoonMark(PlayState* play) {
    Player* player = GET_PLAYER(play);

    return LINK_IS_ADULT && VeteranOverworld_IceStage() == 2 && play->sceneNum == SCENE_ZORAS_FOUNTAIN &&
           SQ(player->actor.world.pos.x - sMarkPos.x) + SQ(player->actor.world.pos.z - sMarkPos.z) < SQ(MARK_RADIUS);
}

// The Sun's Song on the mark calls up the moon where the shot needs it, instead of the usual change of day
s32 VeteranIce_CatchSunsSong(PlayState* play) {
    if (!OnMoonMark(play)) {
        return false;
    }
    sMoonUp = true;
    gSaveContext.dayTime = gSaveContext.skyboxTime = 0;
    Sfx_PlaySfxCentered(NA_SE_SY_CORRECT_CHIME);
    VeteranOverworld_Notify("Night falls. The moon peers through the gap in the cliffs.");
    return true;
}

s32 VeteranIce_SummonedMoon(PlayState* play, Vec3f* direction) {
    if (!sMoonUp || play->sceneNum != SCENE_ZORAS_FOUNTAIN) {
        return false;
    }
    *direction = sMoonDir;
    return true;
}

// An arrow loosed from the mark, aimed at the moon while it stands high
static void WatchForShot(PlayState* play) {
    static Actor* sNocked = NULL;
    static s16 sAimPitch;
    static s16 sAimYaw;
    Player* player = GET_PLAYER(play);
    Actor* arrow;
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
    if (arrow == NULL || arrow->id != ACTOR_EN_ARROW || arrow->parent != NULL || !sMoonUp || !OnMoonMark(play)) {
        return;
    }

    aimDot = Math_SinS(sAimYaw) * Math_CosS(sAimPitch) * sMoonDir.x - Math_SinS(sAimPitch) * sMoonDir.y +
             Math_CosS(sAimYaw) * Math_CosS(sAimPitch) * sMoonDir.z;
    if (aimDot > MOON_AIM_COS) {
        sFallPending = true;
        VeteranOverworld_SetIceStage(3);
    }
}

// Until they are taken, the arrows wait on the mark
static void UpdateReward(PlayState* play) {
    if (LINK_IS_ADULT && VeteranOverworld_IceStage() >= 3 && !Flags_GetTreasure(play, ICE_PRIZE_FLAG)) {
        SpawnProp(play, &sMarkPos, 0, ICE_PRIZE);
    }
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
