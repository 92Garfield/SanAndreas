#include "AutoTargets.h"

#include <common.h>
#include <CEntryExit.h>
#include <CPickups.h>
#include <CPools.h>
#include <CRadar.h>
#include <CTheScripts.h>
#include <CVehicle.h>

#include <cstring>
#include <optional>

namespace {

constexpr char TAXI_SCRIPT[] = "TAXIODD";
constexpr int AREA_OUTSIDE = 0, AREA_EVERYWHERE = 13;

bool IsTaxiJob() {
    for (const CRunningScript* script = CTheScripts::pActiveScripts; script; script = script->m_pNext)
        if (!_strnicmp(script->m_szName, TAXI_SCRIPT, sizeof(script->m_szName))) return true;
    return false;
}

// Mission targets are plain coloured blips. Those with an icon are shops, mission starts and the like.
bool IsMissionBlip(const tRadarTrace& trace) {
    return trace.m_bInUse && trace.m_nRadarSprite == RADAR_SPRITE_NONE
        && (trace.m_nBlipDisplay == BLIP_DISPLAY_BLIP_ONLY || trace.m_nBlipDisplay == BLIP_DISPLAY_BOTH);
}

// Nothing for deleted entities and those inside buildings, where the position means nothing on the map.
std::optional<CVector> GetEntityPosition(CEntity* entity) {
    if (!entity || (entity->m_nAreaCode != AREA_OUTSIDE && entity->m_nAreaCode != AREA_EVERYWHERE)) return std::nullopt;
    return entity->GetPosition();
}

std::optional<CVector> GetPosition(const tRadarTrace& trace) {
    const int handle = static_cast<int>(trace.m_nEntityHandle);
    const CVehicle* playerVehicle = FindPlayerVehicle(-1, false);
    switch (trace.m_nBlipType) {
    case BLIP_COORD: {
        CVector position = trace.m_vecPos;
        if (trace.m_pEntryExit) trace.m_pEntryExit->GetPositionRelativeToOutsideWorld(position);
        return position;
    }
    case BLIP_CAR: {
        CVehicle* vehicle = CPools::GetVehicle(handle);
        if (vehicle && vehicle == playerVehicle) return std::nullopt;
        return GetEntityPosition(vehicle);
    }
    case BLIP_CHAR: {
        CPed* ped = CPools::GetPed(handle);
        if (ped && playerVehicle && ped->bInVehicle && ped->m_pVehicle == playerVehicle) return std::nullopt;
        return GetEntityPosition(ped);
    }
    case BLIP_OBJECT:
        return GetEntityPosition(CPools::GetObject(handle));
    case BLIP_PICKUP: {
        const int index = CPickups::GetActualPickupIndex(handle);
        if (index < 0) return std::nullopt;
        const auto& packed = CPickups::aPickUps[index].m_vecPos;
        return CVector(packed.x / 8.0f, packed.y / 8.0f, packed.z / 8.0f);
    }
    default:
        return std::nullopt;
    }
}

} // namespace

unsigned GetBlipId(const tRadarTrace& trace) {
    return static_cast<unsigned>(&trace - CRadar::ms_RadarTrace + 1) << 16 | trace.m_nCounter;
}

std::vector<RouteTarget> ListAutoTargets(const Settings& settings, const std::vector<Collectible>& shown) {
    std::vector<RouteTarget> targets;
    if (settings.IsAuto(AutoTarget::Collectible))
        for (const Collectible& item : shown) targets.push_back({ 0, item.position });

    // The taxi job counts as a mission for the game too.
    if (!CTheScripts::IsPlayerOnAMission()) return targets;
    if (!settings.IsAuto(IsTaxiJob() ? AutoTarget::Taxi : AutoTarget::Mission)) return targets;
    for (unsigned i = 0; i < MAX_RADAR_TRACES; ++i) {
        const tRadarTrace& trace = CRadar::ms_RadarTrace[i];
        if (!IsMissionBlip(trace)) continue;
        if (const auto position = GetPosition(trace)) targets.push_back({ GetBlipId(trace), *position });
    }
    return targets;
}
