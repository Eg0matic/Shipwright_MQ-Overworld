#include <libultraship/bridge/consolevariablebridge.h>

#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/OTRGlobals.h"
#include "soh/ShipInit.hpp"

extern "C" {
extern PlayState* gPlayState;
#include "functions.h"
#include "macros.h"
#include "variables.h"
#include "src/overlays/actors/ovl_En_Box/z_en_box.h"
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

static void RegisterVeteranOverworld() {
    bool enabled = CVAR_VETERAN_VALUE && !IS_RANDO && !IS_BOSS_RUSH;

    COND_ID_HOOK(OnActorInit, ACTOR_EN_BOX, enabled, [](void* actorRef) {
        EnBox* chest = static_cast<EnBox*>(actorRef);
        if (gPlayState->sceneNum == SCENE_GROTTOS && chest->dyna.actor.params == DMT_STORMS_GROTTO_CHEST_PARAMS) {
            SetChestItem(chest, GI_HEART_PIECE);
        }
    });

    COND_VB_SHOULD(VB_SET_SKULL_KID_SARIAS_SONG_ITEM, enabled, {
        s16* getItemId = va_arg(args, s16*);
        *getItemId = GI_RUPEE_PURPLE;
    });
}

static RegisterShipInitFunc initFunc(RegisterVeteranOverworld, { CVAR_VETERAN_NAME, "IS_RANDO", "IS_BOSS_RUSH" });
