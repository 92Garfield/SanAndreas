#pragma once

#include "Settings.h"
#include "WireframeRenderer.h"

#include <CBuilding.h>
#include <CCollisionData.h>

#include <unordered_map>
#include <vector>

// The solid, fixed parts of the map: walls, floors, ceilings, roads and terrain.
class WorldHitboxes {
public:
    WorldHitboxes(const Settings& settings, WireframeRenderer& renderer) : m_settings(settings), m_renderer(renderer) {}

    void Add(const CVector& centre);

private:
    struct Edge { CVector a, b; }; // relative to the entity
    using Edges = std::vector<Edge>;

    static Edges FindOutline(CCollisionData& data);
    const Edges& GetOutline(int modelIndex, CCollisionData& data);
    void AddBuilding(CBuilding* building, CCollisionData& data, const CVector& centre);

    const Settings& m_settings;
    WireframeRenderer& m_renderer;
    // By model index. Holds copies, so it stays valid when the game unloads the collision.
    std::unordered_map<int, Edges> m_outlines;
};
