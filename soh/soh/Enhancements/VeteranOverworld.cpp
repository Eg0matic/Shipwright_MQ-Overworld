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
#include "src/overlays/actors/ovl_En_Ex_Item/z_en_ex_item.h"
#include "src/overlays/actors/ovl_En_Fr/z_en_fr.h"
#include "src/overlays/actors/ovl_En_Sth/z_en_sth.h"
GetItemEntry ItemTable_RetrieveEntry(s16 modIndex, s16 getItemID);
}

#define CVAR_VETERAN_NAME CVAR_ENHANCEMENT("VeteranOverworld")
#define CVAR_VETERAN_VALUE CVarGetInteger(CVAR_VETERAN_NAME, 0)

// Death Mountain Trail storms grotto chest: type 5, huge rupee, treasure flag 0x17
static constexpr s16 DMT_STORMS_GROTTO_CHEST_PARAMS = 0x5AD7;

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
        if (gPlayState->sceneNum == SCENE_GROTTOS && chest->dyna.actor.params == DMT_STORMS_GROTTO_CHEST_PARAMS) {
            SetChestItem(chest, GI_HEART_PIECE);
            UseLargeChest(chest);
        }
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
        // params 1 and 3 are the 10 and 30 token rewards. The second check stops a wallet downgrade.
        if (sth->actor.params == 3 || (sth->actor.params == 1 && CUR_UPG_VALUE(UPG_WALLET) >= 2)) {
            *getItemId = GI_RUPEE_GOLD;
        }
    });
}

static RegisterShipInitFunc initFunc(RegisterVeteranOverworld, { CVAR_VETERAN_NAME, "IS_RANDO", "IS_BOSS_RUSH" });
