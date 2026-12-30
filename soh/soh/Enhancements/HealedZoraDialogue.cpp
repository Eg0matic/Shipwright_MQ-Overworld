// Lines for the Zora who return to the Domain, River and Lake Hylia after the Water Temple. Their text ids are picked
// in EnZo_GetTextId; the actors themselves come from the healed room setups of the decay mods.
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/custom-message/CustomMessageManager.h"
#include "soh/ShipInit.hpp"

#define HEALED_ZORA_TEXT 0x71C0

static const char* sHealedZoraLines[] = {
    "You came from the Field? Tell me... is it spring out there?",
    "I can swim again! I may never get out.",
    "I was praying when the ice took me. I suppose someone listened.",
    "Ah... choo! Seven years of cold, and it all arrives at once.",
    "I dreamed for so long. Was it really seven years?",
    "Princess Ruto is safe? She won't be coming home, will she...",
    "I was going to Hyrule Castle for help. Am I too late?",
    "The Domain was freezing, so I swam down to search the Water Temple... and the lake is back! Was that you?",
};

static void BuildHealedZoraMessage(uint16_t* textId, bool* loadFromMessageTable) {
    std::string line = sHealedZoraLines[*textId - HEALED_ZORA_TEXT];
    CustomMessage message(line);
    message.AutoFormat();
    message.LoadIntoFont();
    *loadFromMessageTable = false;
}

static void RegisterHealedZoraDialogue() {
    for (uint16_t i = 0; i < sizeof(sHealedZoraLines) / sizeof(sHealedZoraLines[0]); i++) {
        // not COND_ID_HOOK: it keeps one hook per call site, so a loop would leave only the last line
        GameInteractor::Instance->RegisterGameHookForID<GameInteractor::OnOpenText>(HEALED_ZORA_TEXT + i,
                                                                                    BuildHealedZoraMessage);
    }
}

static RegisterShipInitFunc initFunc(RegisterHealedZoraDialogue);
