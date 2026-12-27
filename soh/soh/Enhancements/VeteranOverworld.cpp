#include <libultraship/bridge/consolevariablebridge.h>

#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/OTRGlobals.h"
#include "soh/ShipInit.hpp"

extern "C" {
extern PlayState* gPlayState;
#include "functions.h"
#include "macros.h"
#include "variables.h"
#include "src/overlays/actors/ovl_En_Bom_Bowl_Man/z_en_bom_bowl_man.h"
#include "src/overlays/actors/ovl_En_Box/z_en_box.h"
#include "src/overlays/actors/ovl_En_Dnt_Jiji/z_en_dnt_jiji.h"
#include "src/overlays/actors/ovl_En_Ex_Item/z_en_ex_item.h"
#include "src/overlays/actors/ovl_En_Fr/z_en_fr.h"
#include "src/overlays/actors/ovl_En_Sth/z_en_sth.h"
GetItemEntry ItemTable_RetrieveEntry(s16 modIndex, s16 getItemID);
}

#define CVAR_VETERAN_NAME CVAR_ENHANCEMENT("VeteranOverworld")
#define CVAR_VETERAN_VALUE CVarGetInteger(CVAR_VETERAN_NAME, 0)

// Vanilla params of the generic grotto chests we change (type, item and treasure flag)
static constexpr s16 DMT_STORMS_GROTTO_CHEST_PARAMS = 0x5AD7;
static constexpr s16 LW_SHORTCUTS_GROTTO_CHEST_PARAMS = 0x59B4;
static constexpr s16 DMC_UPPER_GROTTO_CHEST_PARAMS = 0x5CFA;

static void SetChestItem(EnBox* chest, s16 getItemId) {
    chest->dyna.actor.params = (chest->dyna.actor.params & ~(0x7F << 5)) | (getItemId << 5);
    chest->getItemEntry = ItemTable_RetrieveEntry(MOD_NONE, getItemId);
}

static void UseLargeChest(EnBox* chest) {
    chest->type = ENBOX_TYPE_BIG_DEFAULT;
    chest->dyna.actor.params &= 0x0FFF;
    Actor_SetScale(&chest->dyna.actor, 0.01f);
    Actor_SetFocus(&chest->dyna.actor, 40.0f);
}

static void RegisterVeteranOverworld() {
    bool enabled = CVAR_VETERAN_VALUE && !IS_RANDO && !IS_BOSS_RUSH;

    COND_ID_HOOK(OnActorInit, ACTOR_EN_BOX, enabled, [](void* actorRef) {
        EnBox* chest = static_cast<EnBox*>(actorRef);
        if (gPlayState->sceneNum != SCENE_GROTTOS) {
            return;
        }

        switch (chest->dyna.actor.params) {
            case DMT_STORMS_GROTTO_CHEST_PARAMS:
                SetChestItem(chest, GI_HEART_PIECE);
                break;
            case LW_SHORTCUTS_GROTTO_CHEST_PARAMS:
                SetChestItem(chest, CUR_UPG_VALUE(UPG_STICKS) >= 2 ? GI_STICK_UPGRADE_30 : GI_STICK_UPGRADE_20);
                break;
            case DMC_UPPER_GROTTO_CHEST_PARAMS:
                SetChestItem(chest, GI_SWORD_KNIFE);
                break;
            default:
                return;
        }
        UseLargeChest(chest);
    });

    COND_VB_SHOULD(VB_SET_SKULL_KID_SARIAS_SONG_ITEM, enabled, {
        s16* getItemId = va_arg(args, s16*);
        *getItemId = GI_RUPEE_PURPLE;
    });

    COND_VB_SHOULD(VB_SET_MAN_ON_ROOF_ITEM, enabled, {
        s16* getItemId = va_arg(args, s16*);
        *getItemId = GI_RUPEE_GOLD;
    });

    COND_VB_SHOULD(VB_SET_LOST_DOG_ITEM, enabled, {
        s16* getItemId = va_arg(args, s16*);
        if (*getItemId == GI_HEART_PIECE) {
            *getItemId = GI_RUPEE_GOLD;
        }
    });

    // The choir minigame only; the Song of Storms heart piece stays
    COND_VB_SHOULD(VB_SET_FROGS_OCARINA_REWARD, enabled, {
        EnFr* frog = va_arg(args, EnFr*);
        if (frog->songIndex == FROG_CHOIR_SONG && frog->reward == GI_HEART_PIECE) {
            frog->reward = GI_RUPEE_PURPLE;
        }
    });

    COND_VB_SHOULD(VB_SET_OCARINA_MEMORY_GAME_ITEM, enabled, {
        s16* getItemId = va_arg(args, s16*);
        if (*getItemId == GI_HEART_PIECE) {
            *getItemId = GI_RUPEE_PURPLE;
        }
    });

    // Replace the heart piece prize, so the prize on display matches
    COND_VB_SHOULD(VB_SET_BOMBCHU_BOWLING_PRIZE, enabled, {
        EnBomBowlMan* bowlingGirl = va_arg(args, EnBomBowlMan*);
        s16* prize = va_arg(args, s16*);
        if (bowlingGirl->prizeSelect == 3) {
            *prize = EXITEM_PURPLE_RUPEE_BOWLING;
            *should = false;
        }
    });

    COND_VB_SHOULD(VB_SET_SKULLTULA_REWARD_ITEM, enabled, {
        EnSth* sth = va_arg(args, EnSth*);
        u16* getItemId = va_arg(args, u16*);
        // params 1, 2 and 3 are the 10, 20 and 30 token rewards
        switch (sth->actor.params) {
            case 1:
                *getItemId = GI_STONE_OF_AGONY;
                break;
            case 2:
                // A wallet found elsewhere must not be downgraded
                *getItemId = CUR_UPG_VALUE(UPG_WALLET) == 0 ? GI_WALLET_ADULT : GI_RUPEE_GOLD;
                break;
            case 3:
                *getItemId = GI_RUPEE_GOLD;
                break;
        }
    });

    // Only the stick upgrade moves; the Mask of Truth nut upgrade stays
    COND_VB_SHOULD(VB_SET_DEKU_THEATER_ITEM, enabled, {
        EnDntJiji* scrub = va_arg(args, EnDntJiji*);
        if (scrub->getItemId == GI_STICK_UPGRADE_20 || scrub->getItemId == GI_STICK_UPGRADE_30) {
            scrub->getItemId = GI_RUPEE_RED;
        }
    });
}

static RegisterShipInitFunc initFunc(RegisterVeteranOverworld, { CVAR_VETERAN_NAME, "IS_RANDO", "IS_BOSS_RUSH" });
