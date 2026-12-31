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
    for (size_t i = REACH; i + REACH < places.size() + 1; ++i) {
        bool isSharp = false;
        if (i + REACH < places.size()) {
            const Point before{ places[i].x - places[i - REACH].x, places[i].y - places[i - REACH].y };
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
