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

    const auto late = FindCorners({ { 0, 0 }, { 6, 0 }, { 6, 100 } });
    Check(late.size() == 1 && std::abs(late[0] - 6) < 4, "finds a corner right after the start");

    for (const float speed : { 3.0f, 15.0f, 35.0f }) { // on foot, in town, fast
        std::printf("      towards two corners at %.0f metres per second\n", speed);
        const std::vector<float> corners{ 200, 240 };
        const float lead = 5 + speed * 0.6f, notice = std::min(30 + speed * 2.5f, 90.0f), seconds = 1 / 30.0f;
        CornerGuide guide;
        float shownAt = -1, last = 0, slowest = 1e9f;
        bool isTooFar = false, isBehind = false, isWaitingThere = false;
        for (float progress = 0; progress < 400; progress += speed * seconds) {
            guide.Update(corners, progress, progress + lead, notice, speed, seconds);
            const float along = guide.GetAlong();
            if (shownAt < 0 && along >= 210) shownAt = progress;
            if (progress < 200 && along > std::max(220.0f, progress + lead) + 0.01f) isTooFar = true;
            if (along < progress + lead - 0.01f) isBehind = true;
            if (progress < 200) isWaitingThere = along > 215;
            slowest = std::min(slowest, 200 - shownAt);
            last = along - progress;
        }
        Check(shownAt > 0 && slowest > std::max(15.0f, speed), "shows the turn at least 15 m and a second before it");
        Check(!isTooFar, "shows only the first of two corners");
        Check(!isBehind, "never falls behind its usual place");
        Check(isWaitingThere, "is behind the corner when the player gets there");
        Check(std::abs(last - lead) < 0.01f, "leads as usual afterwards");
    }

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
