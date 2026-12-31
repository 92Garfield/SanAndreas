#include "Collectibles.h"

#include <plugin.h>
#include <CPickups.h>
#include <CStuntJumpManager.h>
#include <CTagManager.h>
#include <eModelID.h>

#include <algorithm>

namespace {

constexpr int SPRAYED_ALPHA = 228; // the game counts a tag as done above this

template <class Add> void ForEachTag(Add add) {
    // plugin-sdk declares CTagManager's variables but does not define them. 1.0 US addresses:
    const auto* tags = reinterpret_cast<const tTagDesc*>(0xA9A8C0);
    const int count = std::min<int>(*reinterpret_cast<const int*>(0xA9AD70), CTagManager::MAX_TAGS);
    for (int i = 0; i < count; ++i)
        if (tags[i].m_pEntity && tags[i].m_nAlpha <= SPRAYED_ALPHA)
            add(CollectibleType::Tag, tags[i].m_pEntity->GetPosition());
}

// The game removes these pickups once they are collected.
template <class Add> void ForEachPickup(Add add) {
    for (unsigned i = 0; i < MAX_NUM_PICKUPS; ++i) {
        const CPickup& pickup = CPickups::aPickUps[i];
        if (pickup.m_nPickupType == PICKUP_NONE) continue;
        const CVector position(pickup.m_vecPos.x / 8.0f, pickup.m_vecPos.y / 8.0f, pickup.m_vecPos.z / 8.0f);
        if (pickup.m_nPickupType == PICKUP_SNAPSHOT)             add(CollectibleType::Snapshot, position);
        else if (pickup.m_nModelIndex == MODEL_CJ_HORSE_SHOE)    add(CollectibleType::Horseshoe, position);
        else if (pickup.m_nModelIndex == MODEL_CJ_OYSTER)        add(CollectibleType::Oyster, position);
    }
}

template <class Add> void ForEachStuntJump(Add add) {
    CStuntJumpsPool* pool = CStuntJumpManager::mp_poolStuntJumps;
    if (!pool) return;
    for (int i = 0; i < pool->m_nSize; ++i) {
        const CStuntJump* jump = pool->GetAt(i);
        if (jump && !jump->done) add(CollectibleType::StuntJump, (jump->start.m_vecMin + jump->start.m_vecMax) * 0.5f);
    }
}

template <class Add> void ForEachRemaining(Add add) {
    ForEachTag(add);
    ForEachPickup(add);
    ForEachStuntJump(add);
}

} // namespace

std::vector<Collectible> ListRemaining(const Settings& settings) {
    std::vector<Collectible> items;
    ForEachRemaining([&](CollectibleType type, const CVector& position) {
        if (settings.IsShown(type)) items.push_back({ type, position });
    });
    return items;
}

std::array<int, TYPE_COUNT> CountRemaining() {
    std::array<int, TYPE_COUNT> counts{};
    ForEachRemaining([&](CollectibleType type, const CVector&) { ++counts[static_cast<int>(type)]; });
    return counts;
}
