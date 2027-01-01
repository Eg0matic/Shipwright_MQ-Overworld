#include <memory>
#include <string>
#include <utility>

#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"
#include "soh/ResourceManagerHelpers.h"
#include "soh/ShipInit.hpp"
#include "soh/resource/type/Scene.h"

extern "C" {
#include "functions.h"
#include "macros.h"
#include "variables.h"
}

// Lets a mod replace an adult setup once a temple is complete: "<setup name>_AfterWater" and so on.
[[nodiscard("returns the header to execute")]] static SOH::Scene* GetTempleClearedHeader(SOH::Scene* header) {
    if ((gSaveContext.sceneLayer != SCENE_LAYER_ADULT_DAY) && (gSaveContext.sceneLayer != SCENE_LAYER_ADULT_NIGHT)) {
        return header;
    }

    const std::pair<const char*, bool> temples[] = {
        { "_AfterForest", Flags_GetEventChkInf(EVENTCHKINF_USED_FOREST_TEMPLE_BLUE_WARP) != 0 },
        { "_AfterFire", Flags_GetEventChkInf(EVENTCHKINF_USED_FIRE_TEMPLE_BLUE_WARP) != 0 },
        { "_AfterWater", Flags_GetEventChkInf(EVENTCHKINF_USED_WATER_TEMPLE_BLUE_WARP) != 0 },
        { "_AfterSpirit", Flags_GetRandomizerInf(RAND_INF_DUNGEONS_DONE_SPIRIT_TEMPLE) != 0 },
        { "_AfterShadow", Flags_GetRandomizerInf(RAND_INF_DUNGEONS_DONE_SHADOW_TEMPLE) != 0 },
    };

    std::string path = header->GetInitData()->Path;
    if (path.starts_with(Ship::IResource::gAltAssetPrefix)) {
        path.erase(0, Ship::IResource::gAltAssetPrefix.length());
    }

    for (const auto& [suffix, isComplete] : temples) {
        if (!isComplete) {
            continue;
        }
        const auto clearedHeader =
            std::static_pointer_cast<SOH::Scene>(ResourceMgr_GetResourceByNameHandlingMQ((path + suffix).c_str()));
        if (clearedHeader != nullptr) {
            return clearedHeader.get();
        }
    }

    return header;
}

static void RegisterTempleClearedSceneHeaders() {
    COND_VB_SHOULD(VB_EXECUTE_ALTERNATE_SCENE_HEADER, true, {
        SOH::Scene** header = va_arg(args, SOH::Scene**);
        *header = GetTempleClearedHeader(*header);
    });
}

static RegisterShipInitFunc initFunc(RegisterTempleClearedSceneHeaders, { "" });
