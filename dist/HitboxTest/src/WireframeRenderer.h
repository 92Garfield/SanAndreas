#pragma once

#include "Settings.h"

#include <CVector.h>

#include <vector>

// Collects lines in world space and sends them to the graphics card in one go.
class WireframeRenderer {
public:
    explicit WireframeRenderer(const Settings& settings) : m_settings(settings) {}

    void AddLine(const CVector& a, const CVector& b, const HitboxType& type);
    void AddSphere(const CVector& centre, float radius, const HitboxType& type);
    // The corners must be in the order of BoxCorner(). The box may be rotated.
    void AddBox(const CVector (&corners)[8], const HitboxType& type);

    // Draws the collected lines and starts over.
    void Flush();

private:
    using Lines = std::vector<RwIm3DVertex>; // two vertices per line

    static void Flush(Lines& lines, bool isDepthTested);

    const Settings& m_settings;
    Lines m_xrayLines, m_depthTestedLines;
};
