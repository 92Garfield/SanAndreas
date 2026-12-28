#include "WorldHitboxes.h"

#include "CollisionShapes.h"
#include "Geometry.h"

#include <CPools.h>

#include <algorithm>
#include <cmath>

namespace {

constexpr float  FLAT_COSINE       = 0.999f; // triangles at a smaller angle than this count as one flat surface
constexpr size_t MAX_CACHED_MODELS = 1000;   // limits the memory used while travelling across the map

float Dot(const CVector& a, const CVector& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

CVector TriangleNormal(const CVector (&points)[3]) {
    const CVector u = points[1] - points[0], v = points[2] - points[0];
    const CVector normal(u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x);
    const float length = std::sqrt(Dot(normal, normal));
    return length > 0.0f ? normal * (1.0f / length) : normal;
}

CVector NearestPointOnLine(const CVector& a, const CVector& b, const CVector& point) {
    const CVector along = b - a;
    const float lengthSquared = Dot(along, along);
    if (lengthSquared <= 0.0f) return a;
    return a + along * std::clamp(Dot(point - a, along) / lengthSquared, 0.0f, 1.0f);
}

} // namespace

void WorldHitboxes::Add(const CVector& centre) {
    auto* pool = CPools::ms_pBuildingPool;
    if (m_settings.world.alpha <= 0 || !pool) return;
    for (int i = 0; i < pool->m_nSize; ++i) {
        CBuilding* building = pool->GetAt(i);
        // Invisible buildings are drawn too: they are solid. Distant low-detail models have no collision.
        if (!building || !building->bUsesCollision) continue;
        CColModel* model = building->GetColModel();
        if (!model || !model->m_pColData) continue; // not loaded
        // One model can cover a whole block, so its origin may be far away.
        const float reach = m_settings.distance + model->m_boundSphere.m_fRadius;
        if (!IsNear(building->GetBoundCentre(), centre, reach) || !building->GetIsOnScreen()) continue;
        AddBuilding(building, *model->m_pColData, centre);
    }
}

void WorldHitboxes::AddBuilding(CBuilding* building, CCollisionData& data, const CVector& centre) {
    AddSpheresAndBoxes(m_renderer, building, data, m_settings.world);
    if (!data.m_pTriangles || !data.m_pVertices) return;
    for (const Edge& edge : GetOutline(building->m_nModelIndex, data)) {
        const CVector a = building->TransformFromObjectSpace(edge.a), b = building->TransformFromObjectSpace(edge.b);
        if (IsNear(NearestPointOnLine(a, b, centre), centre, static_cast<float>(m_settings.distance)))
            m_renderer.AddLine(a, b, m_settings.world);
    }
}

const WorldHitboxes::Edges& WorldHitboxes::GetOutline(int modelIndex, CCollisionData& data) {
    if (const auto found = m_outlines.find(modelIndex); found != m_outlines.end()) return found->second;
    if (m_outlines.size() >= MAX_CACHED_MODELS) m_outlines.clear();
    return m_outlines[modelIndex] = FindOutline(data);
}

// Every triangle edge once, without the ones that only divide a flat surface.
WorldHitboxes::Edges WorldHitboxes::FindOutline(CCollisionData& data) {
    struct Side {
        int first, second; // vertex indices, smaller one first
        CVector normal;
    };
    std::vector<Side> sides;
    sides.reserve(data.m_nNumTriangles * 3);
    for (int i = 0; i < data.m_nNumTriangles; ++i) {
        const CColTriangle& triangle = data.m_pTriangles[i];
        const int indices[3] = { triangle.m_nVertA, triangle.m_nVertB, triangle.m_nVertC };
        CVector points[3];
        for (int k = 0; k < 3; ++k)
            data.GetTrianglePoint(points[k], indices[k]);
        const CVector normal = TriangleNormal(points);
        for (int k = 0; k < 3; ++k) {
            const auto [first, second] = std::minmax({ indices[k], indices[(k + 1) % 3] });
            sides.push_back({ first, second, normal });
        }
    }
    std::sort(sides.begin(), sides.end(), [](const Side& a, const Side& b) {
        return a.first != b.first ? a.first < b.first : a.second < b.second;
    });

    Edges edges;
    for (size_t start = 0, end; start < sides.size(); start = end) {
        const Side& side = sides[start];
        for (end = start + 1; end < sides.size(); ++end)
            if (sides[end].first != side.first || sides[end].second != side.second) break;
        if (end - start == 2 && std::abs(Dot(side.normal, sides[start + 1].normal)) > FLAT_COSINE) continue;
        Edge edge;
        data.GetTrianglePoint(edge.a, side.first);
        data.GetTrianglePoint(edge.b, side.second);
        edges.push_back(edge);
    }
    return edges;
}
