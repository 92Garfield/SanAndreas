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

CVector NearestPointOnTriangle(const CVector (&points)[3], const CVector& point) {
    const CVector normal = TriangleNormal(points);
    const CVector onPlane = point - normal * Dot(point - points[0], normal);
    bool isInside = Dot(normal, normal) > 0.0f; // zero for a triangle without a surface
    CVector nearest = points[0];
    float nearestDistance = Dot(point - nearest, point - nearest);
    for (int k = 0; k < 3; ++k) {
        const CVector& a = points[k];
        const CVector& b = points[(k + 1) % 3];
        const CVector along = b - a, offset = onPlane - a;
        const CVector cross(along.y * offset.z - along.z * offset.y, along.z * offset.x - along.x * offset.z,
                            along.x * offset.y - along.y * offset.x);
        if (Dot(cross, normal) < 0.0f) isInside = false;
        const CVector candidate = NearestPointOnLine(a, b, point);
        const float distance = Dot(point - candidate, point - candidate);
        if (distance < nearestDistance) {
            nearest = candidate;
            nearestDistance = distance;
        }
    }
    return isInside ? onPlane : nearest;
}

} // namespace

void WorldHitboxes::Add(const CVector& centre) {
    auto* pool = CPools::ms_pBuildingPool;
    if (!m_settings.world.IsShown() || !pool) return;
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
    const HitboxType& type = m_settings.world;
    const float distance = static_cast<float>(m_settings.distance);
    const Mesh& mesh = GetMesh(building->m_nModelIndex, data);
    if (type.alpha > 0)
        for (const Edge& edge : mesh.outline) {
            const CVector a = building->TransformFromObjectSpace(edge.a), b = building->TransformFromObjectSpace(edge.b);
            if (IsNear(NearestPointOnLine(a, b, centre), centre, distance)) m_renderer.AddLine(a, b, type);
        }
    if (type.fillAlpha > 0)
        for (const Triangle& triangle : mesh.triangles) {
            CVector points[3];
            for (int k = 0; k < 3; ++k)
                points[k] = building->TransformFromObjectSpace(triangle.points[k]);
            if (IsNear(NearestPointOnTriangle(points, centre), centre, distance))
                m_renderer.AddTriangle(points[0], points[1], points[2], type);
        }
}

const WorldHitboxes::Mesh& WorldHitboxes::GetMesh(int modelIndex, CCollisionData& data) {
    if (const auto found = m_meshes.find(modelIndex); found != m_meshes.end()) return found->second;
    if (m_meshes.size() >= MAX_CACHED_MODELS) m_meshes.clear();
    return m_meshes[modelIndex] = { FindOutline(data), CopyTriangles(data) };
}

std::vector<WorldHitboxes::Triangle> WorldHitboxes::CopyTriangles(CCollisionData& data) {
    std::vector<Triangle> triangles(data.m_nNumTriangles);
    for (int i = 0; i < data.m_nNumTriangles; ++i) {
        const CColTriangle& source = data.m_pTriangles[i];
        const int indices[3] = { source.m_nVertA, source.m_nVertB, source.m_nVertC };
        for (int k = 0; k < 3; ++k)
            data.GetTrianglePoint(triangles[i].points[k], indices[k]);
    }
    return triangles;
}

// Every triangle edge once, without the ones that only divide a flat surface.
std::vector<WorldHitboxes::Edge> WorldHitboxes::FindOutline(CCollisionData& data) {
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

    std::vector<Edge> edges;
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
