#include <libultraship/bridge/consolevariablebridge.h>

#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/VeteranOverworld.h"
#include "soh/Enhancements/custom-message/CustomMessageManager.h"
#include "soh/OTRGlobals.h"
#include "soh/SaveManager.h"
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

#define CVAR_VETERAN_VALUE CVarGetInteger(CVAR_VETERAN_NAME, 0)

// Vanilla params of the generic grotto chests we change (type, item and treasure flag)
static constexpr s16 DMT_STORMS_GROTTO_CHEST_PARAMS = 0x5AD7;
static constexpr s16 LW_SHORTCUTS_GROTTO_CHEST_PARAMS = 0x59B4;
static constexpr s16 DMC_UPPER_GROTTO_CHEST_PARAMS = 0x5CFA;

static constexpr s16 GC_MAZE_LEFT_CHEST_PARAMS = 0x5AC0;
static constexpr s16 GC_MAZE_CENTER_CHEST_PARAMS = 0x5AA2;
static constexpr s16 CHEST_ITEM_BITS = 0x7F << 5;

// SetChestItem rewrites the item bits, so chests are matched on type and treasure flag only
static bool IsGoronMazeChest(const Actor* actor, s16 vanillaParams) {
    return gPlayState->sceneNum == SCENE_GORON_CITY &&
           (actor->params & ~CHEST_ITEM_BITS) == (vanillaParams & ~CHEST_ITEM_BITS);
}

enum Charm : uint8_t {
    CHARM_NONE = 0,
    CHARM_RABBIT = 1 << 0,
    CHARM_FOX = 1 << 1,
    CHARM_GORON = 1 << 2,
    CHARM_HERO_MASK = 1 << 3,
};

static uint8_t sCharms = CHARM_NONE;
static uint8_t sPendingMessage = CHARM_NONE;
static uint8_t sHeroMaskWorn = 0;

extern "C" s32 VeteranOverworld_IsActive(void) {
    return CVAR_VETERAN_VALUE && !IS_RANDO && !IS_BOSS_RUSH;
}

static bool HasCharm(Charm charm) {
    return VeteranOverworld_IsActive() && (sCharms & charm);
}

extern "C" s32 VeteranOverworld_HasRabbitCharm(void) {
    return HasCharm(CHARM_RABBIT);
}

extern "C" s32 VeteranOverworld_HasFoxCharm(void) {
    return HasCharm(CHARM_FOX);
}

extern "C" s32 VeteranOverworld_HasGoronCharm(void) {
    return HasCharm(CHARM_GORON);
}

extern "C" s32 VeteranOverworld_ClimbSpeed(void) {
    s32 speed = CVarGetInteger(CVAR_ENHANCEMENT("ClimbSpeed"), 0);
    return VeteranOverworld_HasFoxCharm() ? MAX(speed, 3) : speed;
}

extern "C" s32 VeteranOverworld_BlockPushSpeed(void) {
    s32 speed = CVarGetInteger(CVAR_ENHANCEMENT("FasterBlockPush"), 0);
    return VeteranOverworld_HasGoronCharm() ? MAX(speed, 3) : speed;
}

extern "C" s32 VeteranOverworld_WearingHeroMask(void) {
    return HasCharm(CHARM_HERO_MASK) && sHeroMaskWorn;
}

// L + D-Pad Up puts the Hero's Mask on or off; it never shares Link's face with a vanilla mask
static void UpdateHeroMask() {
    if (!(sCharms & CHARM_HERO_MASK)) {
        return;
    }
    Player* player = GET_PLAYER(gPlayState);
    Input* input = &gPlayState->state.input[0];

    if (CHECK_BTN_ALL(input->cur.button, BTN_L) && CHECK_BTN_ALL(input->press.button, BTN_DUP)) {
        sHeroMaskWorn = !sHeroMaskWorn;
        if (sHeroMaskWorn) {
            player->currentMask = PLAYER_MASK_NONE;
            gSaveContext.ship.maskMemory = PLAYER_MASK_NONE;
        }
        Audio_PlayActorSound2(&player->actor, NA_SE_PL_CHANGE_ARMS);
    } else if (player->currentMask != PLAYER_MASK_NONE) {
        sHeroMaskWorn = 0;
    }
}

// The reward offered alongside a charm is a green rupee, whose textbox is replaced below
static void GrantCharm(Charm charm) {
    if (!(sCharms & charm)) {
        sCharms |= charm;
        sPendingMessage = charm;
    }
}

static void BuildCharmMessage(u16* textId, bool* loadFromMessageTable) {
    if (sPendingMessage == CHARM_NONE || *textId != ItemTable_RetrieveEntry(MOD_NONE, GI_RUPEE_GREEN).textId) {
        return;
    }

    std::string text = sPendingMessage == CHARM_RABBIT  ? "You found the %gRabbit Charm%w!^You now run faster."
                       : sPendingMessage == CHARM_FOX   ? "You found the %gFox Charm%w!^You now climb and crawl faster."
                       : sPendingMessage == CHARM_GORON ? "You found the %gGoron Charm%w!^You now push and lift faster."
                                                        : "You found the %gHero's Mask%w!^Hold L and press D-Pad Up to "
                                                          "wear it.^Targeted enemies show their health.";
    CustomMessage msg(text, text, text);
    msg.Format();
    msg.LoadIntoFont();
    *loadFromMessageTable = false;
    sPendingMessage = CHARM_NONE;
}

static void InitCharms(bool isDebug) {
    sCharms = CHARM_NONE;
    sPendingMessage = CHARM_NONE;
    sHeroMaskWorn = 0;
}

static void LoadCharms() {
    SaveManager::Instance->LoadData("charms", sCharms, (uint8_t)CHARM_NONE);
    SaveManager::Instance->LoadData("heroMaskWorn", sHeroMaskWorn, (uint8_t)0);
}

static void SaveCharms(const SaveContext& saveContext, int sectionID, bool fullSave) {
    SaveManager::Instance->SaveData("charms", sCharms);
    SaveManager::Instance->SaveData("heroMaskWorn", sHeroMaskWorn);
}

static void RegisterVeteranSaveData() {
    SaveManager::Instance->AddInitFunction(InitCharms);
    SaveManager::Instance->AddLoadFunction("veteranOverworld", 1, LoadCharms);
    SaveManager::Instance->AddSaveFunction("veteranOverworld", 1, SaveCharms, true, SECTION_PARENT_NONE);
}

static RegisterShipInitFunc saveInitFunc(RegisterVeteranSaveData);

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
    bool enabled = VeteranOverworld_IsActive();

    COND_HOOK(OnOpenText, enabled, BuildCharmMessage);
    COND_HOOK(OnPlayerUpdate, enabled, UpdateHeroMask);

    COND_VB_SHOULD(VB_CHEST_SET_TREASURE_FLAG, enabled, {
        EnBox* chest = va_arg(args, EnBox*);
        if (IsGoronMazeChest(&chest->dyna.actor, GC_MAZE_LEFT_CHEST_PARAMS)) {
            GrantCharm(CHARM_GORON);
        }
        if (IsGoronMazeChest(&chest->dyna.actor, GC_MAZE_CENTER_CHEST_PARAMS)) {
            GrantCharm(CHARM_HERO_MASK);
        }
    });

    COND_ID_HOOK(OnActorInit, ACTOR_EN_BOX, enabled, [](void* actorRef) {
        EnBox* chest = static_cast<EnBox*>(actorRef);
        if (IsGoronMazeChest(&chest->dyna.actor, GC_MAZE_LEFT_CHEST_PARAMS) ||
            IsGoronMazeChest(&chest->dyna.actor, GC_MAZE_CENTER_CHEST_PARAMS)) {
            SetChestItem(chest, GI_RUPEE_GREEN);
            return;
        }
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
        *getItemId = GI_RUPEE_GREEN;
        GrantCharm(CHARM_FOX);
    });

    COND_VB_SHOULD(VB_SET_LOST_DOG_ITEM, enabled, {
        s16* getItemId = va_arg(args, s16*);
        if (*getItemId == GI_HEART_PIECE) {
            *getItemId = GI_RUPEE_GREEN;
            GrantCharm(CHARM_RABBIT);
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

    // Only the stick charm moves; the Mask of Truth nut charm stays
    COND_VB_SHOULD(VB_SET_DEKU_THEATER_ITEM, enabled, {
        EnDntJiji* scrub = va_arg(args, EnDntJiji*);
        if (scrub->getItemId == GI_STICK_UPGRADE_20 || scrub->getItemId == GI_STICK_UPGRADE_30) {
            scrub->getItemId = GI_RUPEE_RED;
        }
    });
}

static RegisterShipInitFunc initFunc(RegisterVeteranOverworld, { CVAR_VETERAN_NAME, "IS_RANDO", "IS_BOSS_RUSH" });
