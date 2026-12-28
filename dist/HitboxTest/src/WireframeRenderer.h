#pragma once

#include "Settings.h"

#include <CVector.h>

#include <vector>

// Collects lines and filled surfaces in world space and sends them to the graphics card in one go.
class WireframeRenderer {
public:
    explicit WireframeRenderer(const Settings& settings) : m_settings(settings) {}

    void AddLine(const CVector& a, const CVector& b, const HitboxType& type);
    // Visible from both sides.
    void AddTriangle(const CVector& a, const CVector& b, const CVector& c, const HitboxType& type);
    void AddSphere(const CVector& centre, float radius, const HitboxType& type);
    // The corners must be in the order of BoxCorner(). The box may be rotated.
    void AddBox(const CVector (&corners)[8], const HitboxType& type);

    // Draws the collected shapes and starts over.
    void Flush();

private:
    using Vertices = std::vector<RwIm3DVertex>;
    struct Shapes { Vertices lines, triangles; }; // two vertices per line, three per triangle

    static RwIm3DVertex MakeVertex(const CVector& position, const HitboxType& type, int alpha);
    static void Flush(Shapes& shapes, bool isDepthTested);
    static void Flush(Vertices& vertices, RwPrimitiveType primitive);
    void FillSphere(const CVector& centre, float radius, const HitboxType& type);
    Shapes& ShapesFor(const HitboxType& type) { return type.depthTest ? m_depthTested : m_xray; }

    const Settings& m_settings;
    Shapes m_xray, m_depthTested;
};
