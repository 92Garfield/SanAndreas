#include "MapDrawing.h"

#include "ScopedRenderState.h"

#include <CMenuManager.h>
#include <CRadar.h>
#include <CSprite2d.h>

#include <algorithm>
#include <cmath>

namespace {

constexpr float MINIMAP_RADIUS  = 0.97f; // 1 is the middle of the minimap's black ring
constexpr int   BATCH_VERTICES  = 1500;  // a multiple of 3
constexpr float MIN_LINE_PIXELS = 2.0f;  // merge route points that are closer together

Point ToRadar(Point world) {
    CVector2D radar;
    CRadar::TransformRealWorldPointToRadarSpace(radar, CVector2D(world.x, world.y));
    return { radar.x, radar.y };
}

Point RadarToScreen(Point radar) {
    CVector2D screen;
    CRadar::TransformRadarPointToScreenSpace(screen, CVector2D(radar.x, radar.y));
    if (!MapDrawing::IsMapScreen()) return { screen.x, screen.y };
    // On the map screen, the game calculates in its 640 x 448 layout.
    return { screen.x * RsGlobal.maximumWidth / 640.0f, screen.y * RsGlobal.maximumHeight / 448.0f };
}

// Cuts a line to the round minimap. Returns false if nothing is left.
bool ClipToMinimap(Point& a, Point& b) {
    const float dx = b.x - a.x, dy = b.y - a.y;
    const float square = dx * dx + dy * dy;
    if (square <= 0) return false;
    const float half = (a.x * dx + a.y * dy) / square;
    const float root = half * half - (a.x * a.x + a.y * a.y - MINIMAP_RADIUS * MINIMAP_RADIUS) / square;
    if (root <= 0) return false;
    const float first = std::max(-half - std::sqrt(root), 0.0f), last = std::min(-half + std::sqrt(root), 1.0f);
    if (first >= last) return false;
    const Point start = a;
    a = { start.x + dx * first, start.y + dy * first };
    b = { start.x + dx * last, start.y + dy * last };
    return true;
}

} // namespace

float ScreenUnit() { return RsGlobal.maximumHeight / 448.0f; }

void ShapeBatch::AddTriangle(Point a, Point b, Point c, const CRGBA& colour) {
    for (const Point& point : { a, b, c }) {
        RwIm2DVertex vertex{};
        RwIm2DVertexSetScreenX(&vertex, point.x);
        RwIm2DVertexSetScreenY(&vertex, point.y);
        RwIm2DVertexSetScreenZ(&vertex, CSprite2d::NearScreenZ);
        RwIm2DVertexSetRecipCameraZ(&vertex, CSprite2d::RecipNearClip);
        RwIm2DVertexSetIntRGBA(&vertex, colour.r, colour.g, colour.b, colour.a);
        m_vertices.push_back(vertex);
    }
}

void ShapeBatch::AddLine(Point a, Point b, float width, const CRGBA& colour) {
    const float length = Distance(a, b);
    if (length <= 0) return;
    // Slightly longer at both ends, which closes the gaps in bends.
    const float x = (b.x - a.x) / length * width / 2, y = (b.y - a.y) / length * width / 2;
    a = { a.x - x * 0.7f, a.y - y * 0.7f };
    b = { b.x + x * 0.7f, b.y + y * 0.7f };
    const Point corners[] = { { a.x - y, a.y + x }, { a.x + y, a.y - x }, { b.x + y, b.y - x }, { b.x - y, b.y + x } };
    AddTriangle(corners[0], corners[1], corners[2], colour);
    AddTriangle(corners[0], corners[2], corners[3], colour);
}

void ShapeBatch::AddPolygon(Point centre, float radius, const TypeLook& look, const CRGBA& colour) {
    const auto corner = [&](int i) -> Point {
        const float angle = (look.turn + 360.0f * i / look.corners) * 3.14159265f / 180.0f;
        return { centre.x + std::sin(angle) * radius, centre.y - std::cos(angle) * radius };
    };
    for (int i = 0; i < look.corners; ++i)
        AddTriangle(centre, corner(i), corner(i + 1), colour);
}

void ShapeBatch::AddMarker(CollectibleType type, Point centre) {
    const TypeLook& look = TYPE_LOOKS[static_cast<int>(type)];
    // Fewer corners cover less area, so those shapes are made bigger.
    const float radius = (look.corners == 3 ? 3.6f : look.corners == 4 ? 3.2f : 2.7f) * ScreenUnit();
    AddPolygon(centre, radius * (look.corners == 3 ? 1.6f : 1.4f), look, CRGBA(0, 0, 0, 255));
    AddPolygon(centre, radius, look, look.colour);
}

void ShapeBatch::Flush() {
    if (m_vertices.empty()) return;
    ScopedRenderState texture(rwRENDERSTATETEXTURERASTER, nullptr);
    ScopedRenderState depthTest(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(FALSE));
    ScopedRenderState depthWrite(rwRENDERSTATEZWRITEENABLE, reinterpret_cast<void*>(FALSE));
    ScopedRenderState blending(rwRENDERSTATEVERTEXALPHAENABLE, reinterpret_cast<void*>(TRUE));
    ScopedRenderState sourceBlend(rwRENDERSTATESRCBLEND, reinterpret_cast<void*>(rwBLENDSRCALPHA));
    ScopedRenderState destBlend(rwRENDERSTATEDESTBLEND, reinterpret_cast<void*>(rwBLENDINVSRCALPHA));
    ScopedRenderState fog(rwRENDERSTATEFOGENABLE, reinterpret_cast<void*>(FALSE));
    ScopedRenderState culling(rwRENDERSTATECULLMODE, reinterpret_cast<void*>(rwCULLMODECULLNONE));

    const int total = static_cast<int>(m_vertices.size());
    for (int start = 0; start < total; start += BATCH_VERTICES)
        RwIm2DRenderPrimitive(rwPRIMTYPETRILIST, &m_vertices[start], std::min(total - start, BATCH_VERTICES));
    m_vertices.clear();
}

bool MapDrawing::IsMapScreen() { return FrontEndMenuManager.m_bDrawRadarOrMap; }

Point MapDrawing::ToScreen(Point world) { return RadarToScreen(ToRadar(world)); }

void MapDrawing::AddRoute(const std::vector<Point>& points, const CRGBA& colour, float width) {
    if (points.size() < 2) return;
    struct Line { Point a, b; };
    std::vector<Line> lines;
    Point previous = ToRadar(points[0]);
    for (size_t i = 1; i < points.size(); ++i) {
        const Point next = ToRadar(points[i]);
        const bool isLast = i + 1 == points.size();
        if (!isLast && Distance(RadarToScreen(previous), RadarToScreen(next)) < MIN_LINE_PIXELS) continue;
        Point a = previous, b = next;
        previous = next;
        if (IsMapScreen() || ClipToMinimap(a, b)) lines.push_back({ RadarToScreen(a), RadarToScreen(b) });
    }
    // The whole outline first, so that it does not cover the line in bends.
    const float unit = ScreenUnit();
    for (const Line& line : lines) m_shapes.AddLine(line.a, line.b, (width + 1.2f) * unit, CRGBA(0, 0, 0, colour.a));
    for (const Line& line : lines) m_shapes.AddLine(line.a, line.b, width * unit, colour);
}

void MapDrawing::AddMarker(CollectibleType type, Point world) {
    const Point radar = ToRadar(world);
    if (!IsMapScreen() && std::hypot(radar.x, radar.y) > MINIMAP_RADIUS) return;
    m_shapes.AddMarker(type, RadarToScreen(radar));
}
