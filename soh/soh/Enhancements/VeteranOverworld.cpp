#include <libultraship/bridge/consolevariablebridge.h>
#include <libultraship/bridge/resourcebridge.h>

#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/ActorDB.h"
#include "soh/Enhancements/VeteranGrave.h"
#include "soh/Enhancements/VeteranIce.h"
#include "soh/Enhancements/VeteranItemName.h"
#include "soh/Enhancements/VeteranItems.h"
#include "soh/Enhancements/VeteranOverworld.h"
#include "soh/Notification/Notification.h"
#include "soh/Enhancements/custom-message/CustomMessageManager.h"
#include "soh/OTRGlobals.h"
#include "soh/SaveManager.h"
#include "soh/ShipInit.hpp"

#include <string>
#include <utility>
#include <vector>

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
#include "src/overlays/actors/ovl_Obj_Hamishi/z_obj_hamishi.h"
GetItemEntry ItemTable_RetrieveEntry(s16 modIndex, s16 getItemID);
}

#define CVAR_VETERAN_VALUE CVarGetInteger(CVAR_VETERAN_NAME, 0)

// Vanilla params of the generic grotto chests we change (type, item and treasure flag)
static constexpr s16 DMT_STORMS_GROTTO_CHEST_PARAMS = 0x5AD7;
static constexpr s16 LW_SHORTCUTS_GROTTO_CHEST_PARAMS = 0x59B4;
static constexpr s16 DMC_UPPER_GROTTO_CHEST_PARAMS = 0x5CFA;

static constexpr s16 GC_MAZE_LEFT_CHEST_PARAMS = 0x5AC0;
static constexpr s16 GC_MAZE_CENTER_CHEST_PARAMS = 0x5AA2;
static constexpr s16 DMT_WALL_CHEST_PARAMS = 0x5AA1;
static constexpr s16 CHEST_ITEM_BITS = 0x7F << 5;

// SetChestItem rewrites the item bits, so chests are matched on type and treasure flag only
static bool IsChest(const Actor* actor, s16 sceneNum, s16 vanillaParams) {
    return gPlayState->sceneNum == sceneNum && (actor->params & ~CHEST_ITEM_BITS) == (vanillaParams & ~CHEST_ITEM_BITS);
}

enum Charm : uint8_t {
    CHARM_NONE = 0,
    CHARM_RABBIT = 1 << 0,
    CHARM_FOX = 1 << 1,
    CHARM_GORON = 1 << 2,
    CHARM_HERO_MASK = 1 << 3,
    CHARM_STONE_MASK = 1 << 4,
    // The Training Ground's reward, a keener Master Sword
    CHARM_MASTER_EDGE = 1 << 5,
};

static uint8_t sCharms = CHARM_NONE;
static uint8_t sPendingMessage = CHARM_NONE;
// The one of our own masks on Link's face, as its CHARM_ bit
static uint8_t sWornMask = CHARM_NONE;

// The reforged sword quest, in order
enum SwordStage : uint8_t {
    SWORD_NONE = 0,
    SWORD_KEY,        // won from the frogs' choir
    SWORD_STAR_METAL, // from the locked chest in Gerudo Fortress
    SWORD_FORGING,    // left with Medigoron, along with Blue Fire
    SWORD_REFORGED,
    // Added later, so numbered after the rest to keep older saves' meaning
    SWORD_NEEDS_CODEX, // Medigoron has seen the metal and doesn't know how to work it
    SWORD_CODEX,       // dug up by Dampe
};

static uint8_t sSwordStage = SWORD_NONE;
static uint8_t sMagicBoomerang = 0;
// Cleared by the next scene load, so Medigoron needs Link to go away and come back
static bool sJustForged = false;
static std::string sQuestMessage;
static uint8_t sCasingBroken = 0;
static uint8_t sGraveBlockGone = 0;
static bool sCodexDug = false;
// The reward Link is holding up, or about to
static s32 sHeldItem = VETERAN_ITEM_NONE;
static bool sHeldSeen = false;
// Rewards that come out of a conversation, waiting for Link to be free to hold them up
static std::vector<std::pair<s32, std::string>> sItemQueue;

static void HoldItem(s32 item) {
    sHeldItem = item;
    sHeldSeen = false;
}

static void QueueItem(s32 item, const std::string& message) {
    sItemQueue.push_back({ item, message });
}

extern "C" s32 VeteranOverworld_DrawHeldItem(PlayState* play, Player* player) {
    if (sHeldItem == VETERAN_ITEM_NONE || player->getItemEntry.modIndex != MOD_NONE ||
        player->getItemEntry.getItemId != GI_RUPEE_GREEN) {
        return 0;
    }
    VeteranItems_Draw(play, sHeldItem);
    return 1;
}
// How far the Ice Arrows quest has got
static uint8_t sIceStage = 0;
// The Training Ground's final chest, once its Ice Arrows have been swapped out
static s16 sEdgeChestParams = -1;

// The locked chest on the prison roof of Gerudo Fortress, its stone casing, and the flags they use.
// 0x3A is a temporary switch flag, so breaking the casing is remembered in our own save data.
static constexpr s16 STAR_CHEST_PARAMS = (ENBOX_TYPE_SMALL << 12) | (GI_RUPEE_GREEN << 5) | 0x0A;
static constexpr s16 STAR_CASING_FLAG = 0x3A;
static const Vec3f STAR_CHEST_POS = { 320.0f, 1113.0f, -2990.0f };
static bool sSpawningCasing = false;

static bool IsStarChest(const Actor* actor) {
    return gPlayState->sceneNum == SCENE_GERUDOS_FORTRESS && actor->id == ACTOR_EN_BOX &&
           actor->params == STAR_CHEST_PARAMS;
}

extern "C" s32 VeteranOverworld_IsActive(void) {
    return CVAR_VETERAN_VALUE && !IS_RANDO && !IS_BOSS_RUSH;
}

static bool HasCharm(Charm charm) {
    return VeteranOverworld_IsActive() && (sCharms & charm);
}

extern "C" s32 VeteranOverworld_HasRabbitCharm(void) {
    return HasCharm(CHARM_RABBIT);
}

// The Rabbit Charm on the save: its speed now belongs to the boots, so it goes with them
extern "C" s32 VeteranOverworld_WearingPegasusBoots(void) {
    return HasCharm(CHARM_RABBIT) && CUR_EQUIP_VALUE(EQUIP_TYPE_BOOTS) == EQUIP_VALUE_BOOTS_KOKIRI;
}

// Beating Malon's time wins the Golden Horseshoes along with the cow. The game's own flag records the win, so
// nothing new is saved, and a save that already has the cow has the shoes
extern "C" s32 VeteranOverworld_HasGoldenHorseshoes(void) {
    return VeteranOverworld_IsActive() && Flags_GetEventChkInf(EVENTCHKINF_WON_COW_IN_MALONS_RACE);
}

extern "C" s32 VeteranOverworld_HasFoxCharm(void) {
    return HasCharm(CHARM_FOX);
}

extern "C" s32 VeteranOverworld_HasGoronCharm(void) {
    return HasCharm(CHARM_GORON);
}

extern "C" s32 VeteranOverworld_HasMasterUpgrade(void) {
    return HasCharm(CHARM_MASTER_EDGE);
}

extern "C" s32 VeteranOverworld_IceStage(void) {
    return sIceStage;
}

extern "C" void VeteranOverworld_SetIceStage(s32 stage) {
    sIceStage = static_cast<uint8_t>(stage);
}

extern "C" void VeteranOverworld_Notify(const char* message) {
    Notification::Emit({ .message = message });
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
    return HasCharm(CHARM_HERO_MASK) && sWornMask == CHARM_HERO_MASK;
}

extern "C" s32 VeteranOverworld_WearingStoneMask(void) {
    return HasCharm(CHARM_STONE_MASK) && sWornMask == CHARM_STONE_MASK;
}

extern "C" s32 VeteranOverworld_HasMagicBoomerang(void) {
    return VeteranOverworld_IsActive() && sMagicBoomerang;
}

extern "C" s32 VeteranOverworld_HasReforgedSword(void) {
    return VeteranOverworld_IsActive() && sSwordStage == SWORD_REFORGED;
}

extern "C" s32 VeteranOverworld_ChestIsLocked(Actor* chest) {
    return VeteranOverworld_IsActive() && IsStarChest(chest) && (sSwordStage != SWORD_KEY || !sCasingBroken);
}

static Actor* FindActor(u8 category, s16 id, s16 params) {
    for (Actor* actor = gPlayState->actorCtx.actorLists[category].head; actor != NULL; actor = actor->next) {
        if (actor->id == id && (params < 0 || actor->params == params)) {
            return actor;
        }
    }
    return NULL;
}

// Keeps the chest and casing in place while adult Link is in the fortress
static void UpdateStarChest() {
    if (gPlayState->sceneNum != SCENE_GERUDOS_FORTRESS || !LINK_IS_ADULT || gPlayState->roomCtx.curRoom.num != 0 ||
        gPlayState->roomCtx.status != 0 || gPlayState->csCtx.state != CS_STATE_IDLE) {
        return;
    }

    if (Flags_GetSwitch(gPlayState, STAR_CASING_FLAG)) {
        sCasingBroken = 1;
    }

    Actor* chest = FindActor(ACTORCAT_CHEST, ACTOR_EN_BOX, STAR_CHEST_PARAMS);
    if (chest == NULL) {
        Actor_Spawn(&gPlayState->actorCtx, gPlayState, ACTOR_EN_BOX, STAR_CHEST_POS.x, STAR_CHEST_POS.y,
                    STAR_CHEST_POS.z, 0, (s16)0x8000, 0, STAR_CHEST_PARAMS);
        return;
    }

    if (!sCasingBroken && FindActor(ACTORCAT_PROP, ACTOR_OBJ_HAMISHI, STAR_CASING_FLAG) == NULL) {
        sSpawningCasing = true;
        Actor* casing = Actor_Spawn(&gPlayState->actorCtx, gPlayState, ACTOR_OBJ_HAMISHI, STAR_CHEST_POS.x,
                                    STAR_CHEST_POS.y, STAR_CHEST_POS.z - 14.0f, 0, 0x2000, 0, STAR_CASING_FLAG);
        sSpawningCasing = false;
        if (casing != NULL) {
            // Smaller and sunk into the floor, so the front of the chest shows
            Actor_SetScale(casing, 0.3f);
            casing->shape.yOffset = 45.0f;
            ((ObjHamishi*)casing)->collider.dim.radius = 40;
        }
    }

    // Say why it will not open
    Player* player = GET_PLAYER(gPlayState);
    Input* input = &gPlayState->state.input[0];
    if (sSwordStage < SWORD_STAR_METAL && CHECK_BTN_ALL(input->press.button, BTN_A) &&
        Math_Vec3f_DistXYZ(&player->actor.world.pos, &chest->world.pos) < 70.0f &&
        VeteranOverworld_ChestIsLocked(chest)) {
        Audio_PlayActorSound2(&player->actor, NA_SE_SY_ERROR);
        Notification::Emit({ .message = sCasingBroken ? "Locked. The lock bears a Gerudo mark."
                                                      : "Stone has grown around this chest." });
    }
}

static bool sShoesShown = false;

// A page of our own after Malon's speech about the cow
static void BuildHorseshoeMessage(u16* textId, bool* loadFromMessageTable) {
    if (*textId != 0x208F || gSaveContext.language != LANGUAGE_ENG) {
        return;
    }
    // Her words end at the end mark, so ours go in just before it, formatted on their own to leave hers alone
    std::string speech = CustomMessage::LoadVanillaMessageTableEntry(*textId).GetEnglish(MF_RAW);
    size_t end = speech.rfind(CustomMessage::MESSAGE_END());
    if (end == std::string::npos) {
        return;
    }
    CustomMessage present("^And Epona gets a present too!");
    present.Format();
    CustomMessage msg(speech.substr(0, end) + present.GetEnglish(MF_RAW));
    msg.LoadIntoFont();
    *loadFromMessageTable = false;
    if (!sShoesShown) {
        sShoesShown = true;
        QueueItem(VETERAN_ITEM_HORSESHOES, "You got the %yGolden Horseshoes%w!^Epona gallops faster now.");
    }
}

// Riding, warp songs and Farore's Wind void the Running Man's race
static bool sRaceVoid = false;

static void UpdateBootsRace() {
    if (!(gSaveContext.eventInf[1] & 1)) {
        sRaceVoid = false;
        return;
    }
    Player* player = GET_PLAYER(gPlayState);
    bool cheating = (player->stateFlags1 & PLAYER_STATE1_ON_HORSE) || player->itemAction == PLAYER_IA_OCARINA_FAIRY ||
                    player->itemAction == PLAYER_IA_OCARINA_OF_TIME || player->itemAction == PLAYER_IA_FARORES_WIND;

    if (cheating && !sRaceVoid && !HasCharm(CHARM_RABBIT) && gSaveContext.subTimerState != SUBTIMER_STATE_OFF) {
        sRaceVoid = true;
        Notification::Emit({ .message = "The race only counts on foot" });
    }
}

extern "C" s32 VeteranOverworld_BootsRaceOpen(void) {
    return VeteranOverworld_IsActive() && !HasCharm(CHARM_RABBIT) && (gSaveContext.eventInf[1] & 1) && !sRaceVoid &&
           gSaveContext.subTimerSeconds < VETERAN_RACE_TARGET;
}

extern "C" void VeteranOverworld_ShowRaceTime(void) {
    if (!VeteranOverworld_IsActive()) {
        return;
    }
    auto clock = [](s32 seconds) {
        return std::to_string(seconds / 60) + (seconds % 60 < 10 ? ":0" : ":") + std::to_string(seconds % 60);
    };
    Notification::Emit({ .message = "Race time " + clock(gSaveContext.subTimerSeconds) + " (target under " +
                                    clock(VETERAN_RACE_TARGET) + ")" });
}

// The Running Man hands over the boots as he speaks
static void BuildRunnerMessage(u16* textId, bool* loadFromMessageTable) {
    if (*textId != VETERAN_TEXT_RUNNER) {
        return;
    }
    std::string text =
        "Huff... puff... You're here already?! Nobody has ever beaten me!^Take these. You've earned them.";
    CustomMessage msg(text, text, text);
    msg.AutoFormat();
    msg.LoadIntoFont();
    *loadFromMessageTable = false;
    sCharms |= CHARM_RABBIT;
    QueueItem(VETERAN_ITEM_PEGASUS_BOOTS,
              "You got the %gPegasus Boots%w!^They replace your Kokiri Boots. You run faster while you wear them.");
}

// Raise with every build handed out, so an old copy of the game is easy to spot
#define VETERAN_BUILD "27"

// Lays one straight-alpha RGBA pixel over another
static void BlendOver(uint8_t* under, const uint8_t* over) {
    s32 alpha = over[3];
    s32 kept = under[3] * (255 - alpha) / 255;
    s32 total = alpha + kept;

    if (total == 0) {
        return;
    }
    for (s32 i = 0; i < 3; i++) {
        under[i] = static_cast<uint8_t>((over[i] * alpha + under[i] * kept) / total);
    }
    under[3] = static_cast<uint8_t>(total);
}

// The Pegasus Boots take the Kokiri Boots' place in the inventory once found. Their icon is the game's own
// Kokiri Boots, moved over to make room, with our wing at the heel
static void UpdateBootsIcon(bool pegasus) {
    static uint32_t wingedIcon[32 * 32];
    static void* plainIcon = nullptr;
    static bool made = false;

    if (plainIcon == nullptr) {
        plainIcon = gItemIcons[ITEM_BOOTS_KOKIRI];
    }
    if (pegasus && !made) {
        const uint8_t* source = static_cast<const uint8_t*>(ResourceGetDataByName(static_cast<const char*>(plainIcon)));
        if (source == nullptr) {
            return;
        }
        uint8_t* out = reinterpret_cast<uint8_t*>(wingedIcon);
        // The boots sit two pixels further left than in the game's icon
        for (size_t y = 0; y < 32; y++) {
            memcpy(&out[y * 32 * 4], &source[(y * 32 + 2) * 4], 30 * 4);
        }
        for (size_t i = 0; i < sizeof(wingedIcon); i += 4) {
            BlendOver(&out[i], &sPegasusWingFront[i]);
        }
        made = true;
    }
    gItemIcons[ITEM_BOOTS_KOKIRI] = pegasus ? static_cast<void*>(wingedIcon) : plainIcon;
}

// The reforged sword has its own icon in the inventory and on the B button
static void UpdateSwordIcon(bool reforged) {
    static void* plainIcon = nullptr;

    if (plainIcon == nullptr) {
        plainIcon = gItemIcons[ITEM_SWORD_KOKIRI];
    }
    gItemIcons[ITEM_SWORD_KOKIRI] =
        reforged ? const_cast<void*>(static_cast<const void*>(sReforgedSwordIcon)) : plainIcon;
}

// A blue copy of the boomerang's icon, swapped in once the Magic Boomerang is found
static void UpdateBoomerangIcon(bool magic) {
    static uint32_t blueIcon[32 * 32];
    static void* plainIcon = nullptr;
    static bool made = false;

    if (plainIcon == nullptr) {
        plainIcon = gItemIcons[ITEM_BOOMERANG];
    }
    if (magic && !made) {
        const uint8_t* source = static_cast<const uint8_t*>(ResourceGetDataByName(static_cast<const char*>(plainIcon)));
        if (source == nullptr) {
            return;
        }
        uint8_t* out = reinterpret_cast<uint8_t*>(blueIcon);
        for (size_t i = 0; i < sizeof(blueIcon); i += 4) {
            s32 light = (source[i] * 3 + source[i + 1] * 6 + source[i + 2]) / 10;
            out[i] = light * 2 / 5;
            out[i + 1] = light * 4 / 5;
            out[i + 2] = MIN(255, light * 3 / 2 + 30);
            out[i + 3] = source[i + 3];
        }
        made = true;
    }
    gItemIcons[ITEM_BOOMERANG] = magic ? static_cast<void*>(blueIcon) : plainIcon;
}

// Temporary, for testing until the new chests exist: L + D-Pad Right toggles the Magic Boomerang,
// L + D-Pad Left moves the sword quest on one step, L + C-Up gives or takes the Pegasus Boots,
// L + C-Left marks Malon's race won or not
// Hands queued rewards to Link once he is free, and forgets what he holds once he has put it away
static void UpdateHeldItems() {
    Player* player = GET_PLAYER(gPlayState);
    bool holding = player->stateFlags1 & PLAYER_STATE1_GETTING_ITEM;

    if (sHeldItem != VETERAN_ITEM_NONE) {
        if (holding) {
            if (!sHeldSeen && !sItemQueue.empty() && sItemQueue.front().first == sHeldItem) {
                sItemQueue.erase(sItemQueue.begin());
            }
            sHeldSeen = true;
            return;
        }
        if (sHeldSeen) {
            sHeldItem = VETERAN_ITEM_NONE;
        }
    }

    if (sItemQueue.empty() || holding || sPendingMessage != CHARM_NONE || gPlayState->transitionTrigger != 0 ||
        Message_GetState(&gPlayState->msgCtx) != TEXT_STATE_NONE || Player_InBlockingCsMode(gPlayState, player) ||
        (player->stateFlags1 &
         (PLAYER_STATE1_ON_HORSE | PLAYER_STATE1_IN_ITEM_CS | PLAYER_STATE1_CARRYING_ACTOR | PLAYER_STATE1_IN_WATER)) ||
        !(player->actor.bgCheckFlags & 1)) {
        return;
    }
    if (GiveItemEntryWithoutActor(gPlayState, ItemTable_RetrieveEntry(MOD_NONE, GI_RUPEE_GREEN))) {
        HoldItem(sItemQueue.front().first);
        sQuestMessage = sItemQueue.front().second;
    }
}

static void UpdateTestShortcuts() {
    // In quest order, which is not the order of their numbers
    static const uint8_t order[] = { SWORD_NONE,  SWORD_KEY,     SWORD_STAR_METAL, SWORD_NEEDS_CODEX,
                                     SWORD_CODEX, SWORD_FORGING, SWORD_REFORGED };
    static const char* stageNames[] = { "not started", "Gerudo key",   "Star Metal", "needs the Codex",
                                        "Codex found", "at Medigoron", "reforged" };
    Input* input = &gPlayState->state.input[0];

    if (!CHECK_BTN_ALL(input->cur.button, BTN_L)) {
        return;
    }
    if (CHECK_BTN_ALL(input->press.button, BTN_DDOWN)) {
        static const char* iceNames[] = { "not started", "tablet read", "plaque read", "moon struck" };
        sIceStage = static_cast<uint8_t>((sIceStage + 1) % ARRAY_COUNT(iceNames));
        Audio_PlayActorSound2(&GET_PLAYER(gPlayState)->actor, NA_SE_SY_CORRECT_CHIME);
        Notification::Emit({ .message = std::string("Ice Arrows quest: ") + iceNames[sIceStage] });
        return;
    }
    if (CHECK_BTN_ALL(input->press.button, BTN_CLEFT)) {
        bool won = Flags_GetEventChkInf(EVENTCHKINF_WON_COW_IN_MALONS_RACE);
        if (won) {
            Flags_UnsetEventChkInf(EVENTCHKINF_WON_COW_IN_MALONS_RACE);
        } else {
            Flags_SetEventChkInf(EVENTCHKINF_WON_COW_IN_MALONS_RACE);
        }
        Audio_PlayActorSound2(&GET_PLAYER(gPlayState)->actor, NA_SE_SY_CORRECT_CHIME);
        Notification::Emit({ .message = std::string("Golden Horseshoes (and Malon's race): ") + (won ? "no" : "yes") });
        return;
    }
    if (CHECK_BTN_ALL(input->press.button, BTN_CRIGHT)) {
        // Shows each held-up model in turn, without granting anything
        static const char* itemNames[] = { "Pegasus Boots", "Golden Horseshoes",  "Magic Boomerang", "Gerudo key",
                                           "Star Metal",    "Swordsmith's Codex", "Reforged Sword",  "Temple Whetstone",
                                           "Goron Charm",   "Fox Charm",          "Hero's Mask",     "Stone Mask" };
        static size_t next = 0;
        if (sItemQueue.empty()) {
            QueueItem(static_cast<s32>(next) + 1, std::string("Preview: %g") + itemNames[next] + "%w");
            next = (next + 1) % ARRAY_COUNT(itemNames);
        }
        return;
    }
    if (CHECK_BTN_ALL(input->press.button, BTN_CUP)) {
        sCharms ^= CHARM_RABBIT;
        Audio_PlayActorSound2(&GET_PLAYER(gPlayState)->actor, NA_SE_SY_CORRECT_CHIME);
        Notification::Emit({ .message = std::string("Pegasus Boots: ") + ((sCharms & CHARM_RABBIT) ? "yes" : "no") });
        return;
    }
    if (CHECK_BTN_ALL(input->press.button, BTN_DRIGHT)) {
        sMagicBoomerang = !sMagicBoomerang;
    } else if (CHECK_BTN_ALL(input->press.button, BTN_DLEFT)) {
        size_t step = 0;
        while (step < ARRAY_COUNT(order) - 1 && order[step] != sSwordStage) {
            step++;
        }
        sSwordStage = order[(step + 1) % ARRAY_COUNT(order)];
        sJustForged = false;
        if (sSwordStage == SWORD_NONE) {
            sCasingBroken = 0;
            Flags_UnsetSwitch(gPlayState, STAR_CASING_FLAG);
        }
    } else {
        return;
    }
    Audio_PlayActorSound2(&GET_PLAYER(gPlayState)->actor, NA_SE_SY_CORRECT_CHIME);
    size_t named = 0;
    while (named < ARRAY_COUNT(order) - 1 && order[named] != sSwordStage) {
        named++;
    }
    Notification::Emit({
        .message =
            std::string("Sword: ") + stageNames[named] + ". Magic Boomerang: " + (sMagicBoomerang ? "yes" : "no"),
    });
}

static bool UseBlueFire() {
    for (s32 slot = SLOT_BOTTLE_1; slot <= SLOT_BOTTLE_4; slot++) {
        if (gSaveContext.inventory.items[slot] != ITEM_BLUE_FIRE) {
            continue;
        }
        gSaveContext.inventory.items[slot] = ITEM_BOTTLE;
        for (s32 button = 1; button < ARRAY_COUNT(gSaveContext.equips.buttonItems); button++) {
            if (gSaveContext.equips.cButtonSlots[button - 1] == slot) {
                gSaveContext.equips.buttonItems[button] = ITEM_BOTTLE;
                Interface_LoadItemIcon1(gPlayState, button);
            }
        }
        return true;
    }
    return false;
}

// Child Link talking to Medigoron moves the sword quest on
static void BuildMedigoronMessage(u16* textId, bool* loadFromMessageTable) {
    if (gPlayState == nullptr || gPlayState->sceneNum != SCENE_GORON_CITY || LINK_IS_ADULT || *textId < 0x3049 ||
        *textId > 0x304F) {
        return;
    }

    std::string text;
    if (sSwordStage == SWORD_STAR_METAL) {
        sSwordStage = SWORD_NEEDS_CODEX;
        text = "Star metal! But I don't know the secret of working it...^I've heard the %pSheikah smiths%w of old "
               "did wonders with it. Some rest in Kakariko's graveyard. Dampe digs there at night.";
    } else if (sSwordStage == SWORD_NEEDS_CODEX) {
        text = "Find the secret of the %pSheikah smiths%w. Try the graveyard in Kakariko, when Dampe is digging.";
    } else if (sSwordStage == SWORD_CODEX) {
        if (UseBlueFire()) {
            sSwordStage = SWORD_FORGING;
            sJustForged = true;
            text = "The Codex! And you've brought %rBlue Fire%w, just what it calls for!^"
                   "Leave your sword to me. Go for a walk and come back.";
        } else {
            text = "The Codex! It says star metal must be cooled in %rBlue Fire%w...^Bring me some in a bottle.";
        }
    } else if (sSwordStage == SWORD_FORGING) {
        if (sJustForged) {
            text = "Still hammering! Go for a walk.";
        } else {
            sSwordStage = SWORD_REFORGED;
            text = "Done! The finest work I've ever done. Here, take it.";
            QueueItem(VETERAN_ITEM_REFORGED_SWORD, "You got the %gReforged Kokiri Sword%w!^It cuts twice as deep now.");
        }
    } else {
        return;
    }
    CustomMessage msg(text, text, text);
    msg.AutoFormat();
    msg.LoadIntoFont();
    *loadFromMessageTable = false;
}

// Dampe's next good dig turns up the Codex instead of a rupee. With nothing dropped, the game
// says "nothing here", and that textbox is the one replaced.
static void BuildCodexMessage(u16* textId, bool* loadFromMessageTable) {
    if (!sCodexDug || *textId != 0x501A) {
        return;
    }
    std::string text = "Dampe's shovel strikes a rotten box... There's something inside...";
    CustomMessage msg(text, text, text);
    msg.AutoFormat();
    msg.LoadIntoFont();
    *loadFromMessageTable = false;
    sCodexDug = false;
    QueueItem(VETERAN_ITEM_CODEX, "You got the %pSwordsmith's Codex%w!^A Goron smith will want to see this.");
}

// The sunken tablet and the hidden plaque. Reading each in turn moves the Ice Arrows quest on.
static void BuildIceMessage(u16* textId, bool* loadFromMessageTable) {
    // The game's message for the Ice Arrows speaks of a Gerudo treasure, but here they come from the moon
    if (*textId == VETERAN_TEXT_ICE_ARROWS) {
        std::string prize = "You got the %cIce Arrows%w!^Frost from the moon's own keeping. Ready them with your bow, "
                            "and what they strike will freeze.";
        CustomMessage msg(prize, prize, prize, TEXTBOX_TYPE_BLUE);
        msg.AutoFormat(ITEM_ARROW_ICE);
        msg.LoadIntoFont();
        *loadFromMessageTable = false;
        return;
    }
    if (*textId != VETERAN_TEXT_TABLET && *textId != VETERAN_TEXT_PLAQUE) {
        return;
    }
    std::string text;
    bool verse = false;
    if (*textId == VETERAN_TEXT_TABLET) {
        if (!LINK_IS_ADULT) {
            text = "An old tablet, furred with silt. The water won't let you stay long enough to read it.";
        } else if (!Flags_GetEventChkInf(EVENTCHKINF_RAISED_LAKE_HYLIA_WATER)) {
            text = "The carving is too faint to read in the bare daylight.^It seems made to be read %bthrough deep "
                   "water%w.";
        } else if (CUR_EQUIP_VALUE(EQUIP_TYPE_BOOTS) != EQUIP_VALUE_BOOTS_IRON) {
            text = "The water tugs at you. You can't hold still long enough to read.";
        } else {
            sIceStage = static_cast<uint8_t>(MAX(sIceStage, 1));
            text = "An arrow of %bfrost%w sleeps in the moon's keeping.^Its keeper's words are hidden %yhigh behind "
                   "the turning sails%w of the Sheikah's village, where only a child would think to look.";
        }
    } else if (LINK_IS_ADULT) {
        text = "Thick vines have smothered a plaque. They won't give.^Their stems are woody, but not ancient. There "
               "was a time when this wall stood bare.";
    } else if (sIceStage == 0) {
        text = "The plaque is blank, as if waiting for words first read elsewhere.";
    } else {
        sIceStage = static_cast<uint8_t>(MAX(sIceStage, 2));
        verse = true;
        text = "Unseen at your feet&where the %bFish God%w feeds,&yet high where no hand&has flown,^"
               "%psing%w me up to my&midnight throne,&then strike, and the frost&is your own.";
    }
    CustomMessage msg(text, text, text);
    // The verse keeps its own line breaks
    if (verse) {
        msg.Format();
    } else {
        msg.AutoFormat();
    }
    msg.LoadIntoFont();
    *loadFromMessageTable = false;
}

static void RegisterVeteranIceProp() {
    if (gVeteranIceActorId >= 0) {
        return;
    }
    ActorDBInit entry = {
        "En_VeteranIce",
        "Veteran Overworld Ice Arrows prop",
        -1,
        ACTORCAT_BG,
        (ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED),
        OBJECT_GAMEPLAY_KEEP,
        static_cast<u32>(VeteranIce_InstanceSize()),
        (ActorFunc)VeteranIce_Init,
        (ActorFunc)VeteranIce_Destroy,
        (ActorFunc)VeteranIce_UpdateActor,
        (ActorFunc)VeteranIce_Draw,
        nullptr,
    };
    gVeteranIceActorId = ActorDB::Instance->AddEntry(entry).entry.id;
}

static void UpdateIceQuest() {
    // Actors can only be registered once the game is running
    RegisterVeteranIceProp();
    VeteranIce_Update(gPlayState);
}

// L + D-Pad Up cycles none, Hero's Mask, Stone Mask (those found); never alongside a vanilla mask
static void UpdateOwnMasks() {
    Player* player = GET_PLAYER(gPlayState);
    Input* input = &gPlayState->state.input[0];

    if (!(sCharms & (CHARM_HERO_MASK | CHARM_STONE_MASK))) {
        return;
    }
    if (CHECK_BTN_ALL(input->cur.button, BTN_L) && CHECK_BTN_ALL(input->press.button, BTN_DUP)) {
        uint8_t next =
            sWornMask == CHARM_NONE ? CHARM_HERO_MASK : (sWornMask == CHARM_HERO_MASK ? CHARM_STONE_MASK : CHARM_NONE);
        // Skip a mask that hasn't been found
        if (next == CHARM_HERO_MASK && !(sCharms & CHARM_HERO_MASK)) {
            next = CHARM_STONE_MASK;
        }
        if (next == CHARM_STONE_MASK && !(sCharms & CHARM_STONE_MASK)) {
            next = CHARM_NONE;
        }
        sWornMask = next;
        if (sWornMask != CHARM_NONE) {
            player->currentMask = PLAYER_MASK_NONE;
            gSaveContext.ship.maskMemory = PLAYER_MASK_NONE;
        }
        Audio_PlayActorSound2(&player->actor, NA_SE_PL_CHANGE_ARMS);
    } else if (player->currentMask != PLAYER_MASK_NONE) {
        sWornMask = CHARM_NONE;
    }
}

// The reward offered alongside a charm is a green rupee, whose textbox is replaced below
static void GrantCharm(Charm charm) {
    if (!(sCharms & charm)) {
        sCharms |= charm;
        sPendingMessage = charm;
        switch (charm) {
            case CHARM_FOX:
                HoldItem(VETERAN_ITEM_FOX_CHARM);
                break;
            case CHARM_GORON:
                HoldItem(VETERAN_ITEM_GORON_CHARM);
                break;
            case CHARM_HERO_MASK:
                HoldItem(VETERAN_ITEM_HERO_MASK);
                break;
            case CHARM_STONE_MASK:
                HoldItem(VETERAN_ITEM_STONE_MASK);
                break;
            case CHARM_MASTER_EDGE:
                HoldItem(VETERAN_ITEM_WHETSTONE);
                break;
            default:
                break;
        }
    }
}

static void BuildCharmMessage(u16* textId, bool* loadFromMessageTable) {
    if (!sQuestMessage.empty() && *textId == ItemTable_RetrieveEntry(MOD_NONE, GI_RUPEE_GREEN).textId) {
        CustomMessage msg(sQuestMessage, sQuestMessage, sQuestMessage);
        msg.AutoFormat();
        msg.LoadIntoFont();
        *loadFromMessageTable = false;
        sQuestMessage.clear();
        return;
    }
    if (sPendingMessage == CHARM_NONE || *textId != ItemTable_RetrieveEntry(MOD_NONE, GI_RUPEE_GREEN).textId) {
        return;
    }

    std::string text;
    switch (sPendingMessage) {
        case CHARM_RABBIT:
            text =
                "You found the %gPegasus Boots%w!^They replace your Kokiri Boots. You run faster while you wear them.";
            break;
        case CHARM_FOX:
            text = "You found the %gFox Charm%w!^You now climb and crawl faster.";
            break;
        case CHARM_GORON:
            text = "You found the %gGoron Charm%w!^You now push and lift faster.";
            break;
        case CHARM_HERO_MASK:
            text = "You found the %gHero's Mask%w!^Hold L and press D-Pad Up to wear it.^"
                   "Targeted enemies show their health.";
            break;
        case CHARM_MASTER_EDGE:
            text = "You found the %rTemple Whetstone%w!^Your Master Sword now strikes half as hard again.";
            break;
        default:
            text = "You found the %gStone Mask%w!^Hold L and press D-Pad Up to change masks.^"
                   "Roaming monsters will leave you be.";
            break;
    }
    CustomMessage msg(text, text, text);
    msg.AutoFormat();
    msg.LoadIntoFont();
    *loadFromMessageTable = false;
    sPendingMessage = CHARM_NONE;
}

static void InitCharms(bool isDebug) {
    sCharms = CHARM_NONE;
    sPendingMessage = CHARM_NONE;
    sWornMask = CHARM_NONE;
    sSwordStage = SWORD_NONE;
    sMagicBoomerang = 0;
    sJustForged = false;
    sQuestMessage.clear();
    sCasingBroken = 0;
    sCodexDug = false;
    sGraveBlockGone = 0;
    sIceStage = 0;
    sItemQueue.clear();
    sHeldItem = VETERAN_ITEM_NONE;
    sShoesShown = false;
}

static void LoadCharms() {
    SaveManager::Instance->LoadData("charms", sCharms, (uint8_t)CHARM_NONE);
    SaveManager::Instance->LoadData("wornMask", sWornMask, (uint8_t)CHARM_NONE);
    SaveManager::Instance->LoadData("swordStage", sSwordStage, (uint8_t)SWORD_NONE);
    SaveManager::Instance->LoadData("magicBoomerang", sMagicBoomerang, (uint8_t)0);
    SaveManager::Instance->LoadData("casingBroken", sCasingBroken, (uint8_t)0);
    SaveManager::Instance->LoadData("graveBlockGone", sGraveBlockGone, (uint8_t)0);
    SaveManager::Instance->LoadData("iceStage", sIceStage, (uint8_t)0);
}

static void SaveCharms(const SaveContext& saveContext, int sectionID, bool fullSave) {
    SaveManager::Instance->SaveData("charms", sCharms);
    SaveManager::Instance->SaveData("wornMask", sWornMask);
    SaveManager::Instance->SaveData("swordStage", sSwordStage);
    SaveManager::Instance->SaveData("magicBoomerang", sMagicBoomerang);
    SaveManager::Instance->SaveData("casingBroken", sCasingBroken);
    SaveManager::Instance->SaveData("graveBlockGone", sGraveBlockGone);
    SaveManager::Instance->SaveData("iceStage", sIceStage);
}

static void RegisterVeteranSaveData() {
    SaveManager::Instance->AddInitFunction(InitCharms);
    SaveManager::Instance->AddLoadFunction("veteranOverworld", 1, LoadCharms);
    SaveManager::Instance->AddSaveFunction("veteranOverworld", 1, SaveCharms, true, SECTION_PARENT_NONE);
}

static RegisterShipInitFunc saveInitFunc(RegisterVeteranSaveData);

extern "C" s32 VeteranOverworld_GraveBlockCleared(void) {
    return sGraveBlockGone;
}

extern "C" void VeteranOverworld_ClearGraveBlock(void) {
    sGraveBlockGone = 1;
    Notification::Emit({ .message = "The block of time fades. Only a child could fit through what lies behind it." });
}

// The pillar, block of time and target share one actor type of our own
static void RegisterVeteranProp() {
    if (gVeteranPropActorId >= 0) {
        return;
    }
    ActorDBInit entry = {
        "En_VeteranProp",
        "Veteran Overworld prop",
        -1,
        ACTORCAT_BG,
        (ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED),
        OBJECT_GAMEPLAY_KEEP,
        static_cast<u32>(VeteranProp_InstanceSize()),
        (ActorFunc)VeteranProp_Init,
        (ActorFunc)VeteranProp_Destroy,
        (ActorFunc)VeteranProp_Update,
        (ActorFunc)VeteranProp_Draw,
        nullptr,
    };
    gVeteranPropActorId = ActorDB::Instance->AddEntry(entry).entry.id;
}

static void UpdateGraveyard() {
    RegisterVeteranProp();
    VeteranGrave_Update(gPlayState);
}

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
    COND_HOOK(OnOpenText, enabled, BuildRunnerMessage);
    COND_HOOK(OnPlayerUpdate, enabled, UpdateBootsRace);
    COND_HOOK(OnPlayerUpdate, enabled, UpdateOwnMasks);
    COND_HOOK(OnPlayerUpdate, enabled, UpdateTestShortcuts);
    COND_HOOK(OnPlayerUpdate, enabled, UpdateHeldItems);
    COND_HOOK(OnOpenText, enabled, BuildMedigoronMessage);
    COND_HOOK(OnOpenText, enabled, BuildCodexMessage);
    COND_HOOK(OnOpenText, enabled, BuildIceMessage);
    COND_HOOK(OnOpenText, enabled, BuildHorseshoeMessage);
    COND_HOOK(OnPlayerUpdate, enabled, UpdateIceQuest);
    if (!enabled) {
        VeteranIce_CloseWall();
    }
    COND_VB_SHOULD(VB_BE_VALID_GRAVEDIGGING_SPOT, enabled, {
        if (*should && sSwordStage == SWORD_NEEDS_CODEX) {
            sSwordStage = SWORD_CODEX;
            sCodexDug = true;
            *should = false;
        }
    });
    COND_HOOK(OnSceneInit, enabled, [](int16_t sceneNum) {
        sJustForged = false;
        VeteranGrave_OnSceneInit(sceneNum);
        sEdgeChestParams = -1;
    });

    COND_VB_SHOULD(VB_CHEST_SET_TREASURE_FLAG, enabled, {
        EnBox* chest = va_arg(args, EnBox*);
        if (VeteranGrave_IsCaveChest(gPlayState, &chest->dyna.actor)) {
            sMagicBoomerang = 1;
            HoldItem(VETERAN_ITEM_BOOMERANG);
            sQuestMessage = "You found the %bMagic Boomerang%w!^It returns at once and can strike three foes.";
            *should = false;
        }
        if (IsStarChest(&chest->dyna.actor)) {
            sSwordStage = SWORD_STAR_METAL;
            HoldItem(VETERAN_ITEM_STAR_METAL);
            sQuestMessage = "You found a lump of %rstar metal%w!^A Goron smith might know what to do with it.";
            *should = false;
        }
        if (IsChest(&chest->dyna.actor, SCENE_GORON_CITY, GC_MAZE_LEFT_CHEST_PARAMS)) {
            GrantCharm(CHARM_GORON);
        }
        if (IsChest(&chest->dyna.actor, SCENE_GORON_CITY, GC_MAZE_CENTER_CHEST_PARAMS)) {
            GrantCharm(CHARM_HERO_MASK);
        }
        if (IsChest(&chest->dyna.actor, SCENE_DEATH_MOUNTAIN_TRAIL, DMT_WALL_CHEST_PARAMS)) {
            GrantCharm(CHARM_STONE_MASK);
        }
        if (gPlayState->sceneNum == SCENE_GERUDO_TRAINING_GROUND && chest->dyna.actor.params == sEdgeChestParams) {
            GrantCharm(CHARM_MASTER_EDGE);
        }
    });

    COND_HOOK(OnPlayerUpdate, enabled, UpdateStarChest);
    COND_HOOK(OnPlayerUpdate, enabled, UpdateGraveyard);
    COND_HOOK(OnPlayerUpdate, enabled, []() { UpdateBoomerangIcon(sMagicBoomerang != 0); });
    COND_HOOK(OnPlayerUpdate, enabled, []() { UpdateBootsIcon(HasCharm(CHARM_RABBIT)); });
    COND_HOOK(OnPlayerUpdate, enabled, []() { UpdateSwordIcon(sSwordStage == SWORD_REFORGED); });
    if (!enabled) {
        UpdateSwordIcon(false);
        UpdateBootsIcon(false);
    }
    if (!enabled) {
        UpdateBoomerangIcon(false);
    }
    COND_HOOK(OnLoadGame, enabled,
              [](int32_t fileNum) { Notification::Emit({ .message = "Veteran Overworld build " VETERAN_BUILD }); });

    COND_VB_SHOULD(VB_DRAW_CUSTOM_ITEM_NAME, enabled, {
        u32 namedItem = va_arg(args, u32);
        if (namedItem == ITEM_BOOTS_KOKIRI && HasCharm(CHARM_RABBIT) && gSaveContext.language == LANGUAGE_ENG) {
            *should = true;
            memcpy(gPlayState->pauseCtx.nameSegment, sPegasusBootsName, sizeof(sPegasusBootsName));
        }
        if (namedItem == ITEM_SWORD_KOKIRI && sSwordStage == SWORD_REFORGED && gSaveContext.language == LANGUAGE_ENG) {
            *should = true;
            memcpy(gPlayState->pauseCtx.nameSegment, sReforgedSwordName, sizeof(sReforgedSwordName));
        }
        if (namedItem == ITEM_BOOMERANG && sMagicBoomerang && gSaveContext.language == LANGUAGE_ENG) {
            *should = true;
            memcpy(gPlayState->pauseCtx.nameSegment, sMagicBoomerangName, sizeof(sMagicBoomerangName));
        }
    });

    // Open or shut according to the quest, not a treasure flag
    COND_VB_SHOULD(VB_CHEST_CONSIDER_CHEST_OPEN, enabled, {
        EnBox* chest = va_arg(args, EnBox*);
        if (IsStarChest(&chest->dyna.actor)) {
            *should = sSwordStage >= SWORD_STAR_METAL;
        } else if (VeteranGrave_IsCaveChest(gPlayState, &chest->dyna.actor)) {
            *should = sMagicBoomerang != 0;
        }
    });

    // The fortress does not load the boulder's object itself
    COND_VB_SHOULD(VB_SPAWN_ACTOR_WITHOUT_OBJECT, enabled, {
        if (sSpawningCasing || VeteranGrave_IsSpawning()) {
            *should = true;
        }
    });

    // ...and its ReDead
    COND_ID_HOOK(OnActorInit, ACTOR_EN_RD, enabled, [](void* actorRef) {
        if (VeteranGrave_IsCave(gPlayState)) {
            Actor_Kill(static_cast<Actor*>(actorRef));
        }
    });

    COND_ID_HOOK(OnActorInit, ACTOR_EN_BOX, enabled, [](void* actorRef) {
        EnBox* chest = static_cast<EnBox*>(actorRef);
        // Our crypt borrows a grave, so its usual chest goes
        if (VeteranGrave_IsCave(gPlayState) && !VeteranGrave_IsCaveChest(gPlayState, &chest->dyna.actor)) {
            VeteranGrave_TakeCaveChest(&chest->dyna.actor);
            return;
        }
        if (IsChest(&chest->dyna.actor, SCENE_GORON_CITY, GC_MAZE_LEFT_CHEST_PARAMS) ||
            IsChest(&chest->dyna.actor, SCENE_GORON_CITY, GC_MAZE_CENTER_CHEST_PARAMS) ||
            IsChest(&chest->dyna.actor, SCENE_DEATH_MOUNTAIN_TRAIL, DMT_WALL_CHEST_PARAMS)) {
            SetChestItem(chest, GI_RUPEE_GREEN);
            return;
        }
        // The Training Ground gives up its Ice Arrows, which have their own quest, for the sword upgrade
        if (gPlayState->sceneNum == SCENE_GERUDO_TRAINING_GROUND &&
            ((chest->dyna.actor.params >> 5) & 0x7F) == GI_ARROW_ICE) {
            SetChestItem(chest, GI_RUPEE_GREEN);
            sEdgeChestParams = chest->dyna.actor.params;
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
            // The boots she used to give are now the Running Man's prize
            *getItemId = GI_RUPEE_PURPLE;
        }
    });

    // The choir minigame only; the Song of Storms heart piece stays
    COND_VB_SHOULD(VB_SET_FROGS_OCARINA_REWARD, enabled, {
        EnFr* frog = va_arg(args, EnFr*);
        if (frog->songIndex == FROG_CHOIR_SONG && frog->reward == GI_HEART_PIECE) {
            if (sSwordStage == SWORD_NONE) {
                sSwordStage = SWORD_KEY;
                HoldItem(VETERAN_ITEM_GERUDO_KEY);
                sQuestMessage = "The frogs cough up a %rrusty key%w bearing the mark of the Gerudo!";
                frog->reward = GI_RUPEE_GREEN;
            } else {
                frog->reward = GI_RUPEE_PURPLE;
            }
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
