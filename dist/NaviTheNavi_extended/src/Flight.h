#pragma once

#include "StreetGraph.h"

#include <algorithm>
#include <cmath>
#include <vector>

// The maths of the companion's flight. Knows nothing about the game, so the test can run it.

struct PathSpot {
    Point position;
    Point direction;      // of the path at that position, length 1, or 0 if the path has no length
    Point startDirection; // of the path at its start
};

// The place this far along the path, or its end if the path is shorter.
inline PathSpot WalkAlong(const std::vector<Point>& path, float distance) {
    PathSpot spot;
    if (path.empty()) return spot;
    spot.position = path.front();
    bool hasStart = false;
    for (size_t i = 1; i < path.size() && distance > 0; ++i) {
        const Point a = path[i - 1], b = path[i];
        const float length = Distance(a, b);
        if (length < 0.01f) continue;
        spot.direction = { (b.x - a.x) / length, (b.y - a.y) / length };
        if (!hasStart) spot.startDirection = spot.direction;
        hasStart = true;
        const float step = std::min(distance, length);
        spot.position = { a.x + spot.direction.x * step, a.y + spot.direction.y * step };
        distance -= step;
    }
    return spot;
}

// How far along the path its sharp corners are. Compares the way before and after each place, so that a tight
// curve made of many short pieces counts as one corner, and a wide bend or a small kink does not count.
inline std::vector<float> FindCorners(const std::vector<Point>& path) {
    constexpr float SPACING = 3.0f;
    constexpr size_t REACH = 4;             // 12 m to both sides
    constexpr float MAX_COSINE = 0.766f;    // of 40 degrees

    std::vector<Point> places; // evenly spaced along the path
    float next = 0;            // distance to the next place, from the start of the current piece
    for (size_t i = 1; i < path.size(); ++i) {
        const Point a = path[i - 1], b = path[i];
        const float length = Distance(a, b);
        for (; next < length; next += SPACING)
            places.push_back({ a.x + (b.x - a.x) * next / length, a.y + (b.y - a.y) * next / length });
        next -= length;
    }

    std::vector<float> corners;
    size_t first = 0; // where the current corner begins, 0 for none
    for (size_t i = 1; i + REACH < places.size() + 1; ++i) {
        const size_t back = std::min(i, REACH); // a new route can start right before a corner
        bool isSharp = false;
        if (i + REACH < places.size()) {
            const Point before{ places[i].x - places[i - back].x, places[i].y - places[i - back].y };
            const Point after{ places[i + REACH].x - places[i].x, places[i + REACH].y - places[i].y };
            const float lengths = std::hypot(before.x, before.y) * std::hypot(after.x, after.y);
            isSharp = lengths > 0.01f && (before.x * after.x + before.y * after.y) / lengths < MAX_COSINE;
        }
        if (isSharp && !first) first = i;
        if (!isSharp && first) {
            corners.push_back((first + i - 1) * 0.5f * SPACING); // its middle
            first = 0;
        }
    }
    return corners;
}

// Decides how far along the route the companion is. Usually a little ahead of the player. Well before a sharp corner
// it flies on around it, and then back and forth between the corner and the street behind it, so that the player sees
// early which way to turn. Once the player is close to the corner, it waits behind it.
// All distances are in metres from the start of the route.
class CornerGuide {
public:
    static constexpr float BEHIND_CORNER = 20.0f; // waits this far behind the corner
    static constexpr float CLOSE         = 12.0f; // the player is this close to the corner: no more flying back
    static constexpr float SHOW_SPEED    = 12.0f; // metres per second, back and forth
    static constexpr float EXTRA_SPEED   = 15.0f; // on the way to the corner, on top of 1.8 times the player's speed

    void Reset() { *this = {}; }

    // usual: its place without corners. notice: how far before a corner it starts to show it.
    void Update(const std::vector<float>& corners, float progress, float usual, float notice, float playerSpeed, float seconds) {
        // Only the next corner. Showing a later one would hide which way to turn first.
        const auto next = std::upper_bound(corners.begin(), corners.end(), progress);
        if (next != corners.end() && *next <= std::max(progress + notice, usual) && *next + BEHIND_CORNER > m_waitAt) {
            m_corner = *next;
            m_waitAt = m_corner + BEHIND_CORNER;
            m_isComingBack = false;
        }
        const bool wasWaiting = m_isWaiting;
        m_isWaiting = m_waitAt > usual; // remembered, because the usual place moves back when the player brakes
        m_speed = 0;
        if (!m_isWaiting || !wasWaiting) m_along = usual;
        if (!m_isWaiting) return;

        const bool mayComeBack = m_corner > std::max(usual, progress + CLOSE);
        if (!mayComeBack) m_isComingBack = false;
        const float goal = m_isComingBack ? m_corner : m_waitAt;
        const float speed = m_along < m_corner ? playerSpeed * 1.8f + EXTRA_SPEED : std::max(SHOW_SPEED, playerSpeed);
        const float before = m_along;
        const float step = speed * seconds;
        m_along = std::max(m_along + std::clamp(goal - m_along, -step, step), usual);
        if (seconds > 0) m_speed = (m_along - before) / seconds;
        if (m_along == goal) m_isComingBack = !m_isComingBack && mayComeBack;
    }

    float GetAlong() const { return m_along; }
    float GetSpeed() const { return m_speed; } // its own speed at a corner, negative on the way back
    bool IsWaiting() const { return m_isWaiting; }

private:
    float m_along = 0;
    float m_speed = 0;
    float m_corner = 0;
    float m_waitAt = 0; // 0 for nowhere
    bool m_isWaiting = false; // or on the way there
    bool m_isComingBack = false;
};

// Pulls a position towards a moving goal without overshooting. Works for any vector type.
// Without the goal's velocity it would trail far behind a fast car.
template <class Vector>
void FollowGoal(Vector& position, Vector& velocity, const Vector& goal, const Vector& goalVelocity,
                float stiffness, float maxPull, float seconds) {
    constexpr float MAX_STEP = 1.0f / 120.0f; // small steps keep it stable at low frame rates
    Vector movingGoal = goal - goalVelocity * seconds; // where it was at the start of the frame
    while (seconds > 0) {
        const float step = std::min(seconds, MAX_STEP);
        seconds -= step;
        Vector pull = movingGoal - position;
        const float distance = pull.Magnitude();
        if (distance > maxPull) pull = pull * (maxPull / distance);
        velocity = velocity + (pull * (stiffness * stiffness) + (goalVelocity - velocity) * (2.0f * stiffness)) * step;
        position = position + velocity * step;
        movingGoal = movingGoal + goalVelocity * step;
    }
}
