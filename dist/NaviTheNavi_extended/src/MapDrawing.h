#pragma once

#include "Settings.h"
#include "StreetGraph.h"

#include <plugin.h>

#include <vector>

// Size of one line of the game's 448-line screen layout, in pixels.
float ScreenUnit();

// Collects flat shapes in screen pixels and draws them when it goes out of scope.
class ShapeBatch {
public:
    ShapeBatch() = default;
    ~ShapeBatch() { Flush(); }
    ShapeBatch(const ShapeBatch&) = delete;
    ShapeBatch& operator=(const ShapeBatch&) = delete;

    void AddLine(Point a, Point b, float width, const CRGBA& colour);
    void AddMarker(CollectibleType type, Point centre);

private:
    void AddTriangle(Point a, Point b, Point c, const CRGBA& colour);
    void AddPolygon(Point centre, float radius, const TypeLook& look, const CRGBA& colour);
    void Flush();

    std::vector<RwIm2DVertex> m_vertices;
};

// Draws at world positions on the map the game is drawing right now: the minimap or the map screen.
class MapDrawing {
public:
    static bool IsMapScreen();
    static Point ToScreen(Point world);

    void AddRoute(const std::vector<Point>& points, const CRGBA& colour, float width);
    void AddMarker(CollectibleType type, Point world);

private:
    ShapeBatch m_shapes;
};
