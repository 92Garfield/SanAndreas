// Checks the companion's flight without the game.

#include "../Flight.h"

#include <cmath>
#include <cstdio>

namespace {

int failures = 0;

void Check(bool isOk, const char* what) {
    std::printf("%s  %s\n", isOk ? "ok    " : "FAILED", what);
    if (!isOk) ++failures;
}

struct Vec {
    float x = 0, y = 0;
    float Magnitude() const { return std::hypot(x, y); }
};
Vec operator+(Vec a, Vec b) { return { a.x + b.x, a.y + b.y }; }
Vec operator-(Vec a, Vec b) { return { a.x - b.x, a.y - b.y }; }
Vec operator*(Vec a, float f) { return { a.x * f, a.y * f }; }

bool IsAt(Point a, float x, float y) { return Distance(a, { x, y }) < 0.01f; }

} // namespace

int main() {
    const std::vector<Point> corner{ { 0, 0 }, { 0, 0 }, { 10, 0 }, { 10, 10 } };
    const PathSpot spot = WalkAlong(corner, 14);
    Check(IsAt(spot.position, 10, 4), "walks around a corner");
    Check(IsAt(spot.direction, 0, 1) && IsAt(spot.startDirection, 1, 0), "knows both directions");
    Check(IsAt(WalkAlong(corner, 99).position, 10, 10), "stops at the end");
    Check(IsAt(WalkAlong({ { 3, 4 } }, 5).position, 3, 4) && IsAt(WalkAlong({}, 5).position, 0, 0), "accepts paths without length");

    const auto arc = [](float radius) { // a quarter circle between two straight pieces of 100 m
        std::vector<Point> path{ { 0, 0 } };
        for (int i = 0; i <= 30; ++i) {
            const float angle = i * 1.5707963f / 30;
            path.push_back({ 100 + std::sin(angle) * radius, radius - std::cos(angle) * radius });
        }
        path.push_back({ 100 + radius, radius + 100 });
        return path;
    };
    const auto square = FindCorners({ { 0, 0 }, { 100, 0 }, { 100, 100 }, { 200, 100 } });
    Check(square.size() == 2 && std::abs(square[0] - 100) < 4 && std::abs(square[1] - 200) < 4, "finds two corners");
    const auto tight = FindCorners(arc(8));
    Check(tight.size() == 1 && std::abs(tight[0] - 106) < 4, "a tight curve is one corner");
    Check(FindCorners(arc(80)).empty(), "a wide bend is none");
    Check(FindCorners({ { 0, 0 }, { 50, 0 }, { 50, 2 }, { 100, 2 } }).empty(), "a small kink is none");
    Check(FindCorners({}).empty() && FindCorners({ { 1, 1 }, { 1, 1 }, { 2, 1 } }).empty(), "accepts short paths");

    for (const float rate : { 15.0f, 30.0f, 60.0f, 240.0f }) {
        std::printf("      at %.0f frames per second\n", rate);
        const float seconds = 1 / rate;
        Vec position, velocity;
        float furthest = 0;
        for (float t = 0; t < 4; t += seconds) {
            FollowGoal(position, velocity, Vec{ 10, 0 }, Vec{}, 5.0f, 15.0f, seconds);
            furthest = std::max(furthest, position.x);
        }
        Check((position - Vec{ 10, 0 }).Magnitude() < 0.05f, "reaches a goal that stands still");
        Check(furthest < 10.2f, "does not overshoot");

        const Vec speed{ 45, 0 }; // a fast car
        position = velocity = {};
        Vec goal{ 30, 0 };
        for (float t = 0; t < 5; t += seconds) {
            goal = goal + speed * seconds;
            FollowGoal(position, velocity, goal, speed, 5.0f, 15.0f, seconds);
        }
        Check((position - goal).Magnitude() < 0.2f, "keeps up with a fast car");
    }
    std::printf("%d failed\n", failures);
    return failures != 0;
}
