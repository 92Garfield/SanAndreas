// Checks the street graph and the route search on the game's files, without the game.
// Usage: RouteTest.exe <game folder>

#include "../RouteFinder.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>

namespace {

constexpr Point GROVE_STREET{ 2495, -1685 };
int failures = 0;

void Check(bool isOk, const char* what) {
    std::printf("%s  %s\n", isOk ? "ok    " : "FAILED", what);
    if (!isOk) ++failures;
}

float Length(const std::vector<Point>& route) {
    float length = 0;
    for (size_t i = 1; i < route.size(); ++i) length += Distance(route[i - 1], route[i]);
    return length;
}

// Finds script commands with fixed coordinates: the command number, then x, y and z, each a type byte 6 and a float.
std::vector<Point> FindPickups(const std::vector<char>& script, uint16_t command) {
    std::vector<Point> found;
    for (size_t i = 0; i + 17 <= script.size(); ++i) {
        if (std::memcmp(&script[i], &command, 2) || script[i + 2] != 6 || script[i + 7] != 6 || script[i + 12] != 6) continue;
        Point point;
        std::memcpy(&point.x, &script[i + 3], 4);
        std::memcpy(&point.y, &script[i + 8], 4);
        found.push_back(point);
    }
    return found;
}

} // namespace

int main(int count, char** arguments) {
    if (count < 2) return std::puts("Usage: RouteTest.exe <game folder>"), 2;
    const std::string game = std::string(arguments[1]) + "\\";
    using Clock = std::chrono::steady_clock;
    const auto msSince = [](Clock::time_point start) {
        return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    };

    StreetGraph graph;
    Check(!graph.Load(game + "missing\\") && graph.IsEmpty(), "missing files are reported");
    const auto loadStart = Clock::now();
    Check(graph.Load(game + "data\\Paths\\"), "files load");
    std::printf("        %.1f ms, %d islands\n", msSince(loadStart), graph.GetIslandCount());
    Check(graph.GetNodes().size() == 30587, "30587 vehicle nodes");
    std::vector<int> sizes(graph.GetIslandCount());
    for (const auto& node : graph.GetNodes()) if (node.island >= 0) ++sizes[node.island];
    Check(!sizes.empty() && *std::max_element(sizes.begin(), sizes.end()) == 27083, "27083 nodes in the main network");

    RouteFinder finder(graph);
    double slowest = 0;
    const auto find = [&](Point from, Point to, bool obeyOneWay) {
        const auto start = Clock::now();
        auto route = finder.Find(from, nullptr, to, obeyOneWay);
        slowest = std::max(slowest, msSince(start));
        return route;
    };
    const struct { const char* name; Point point; } places[] = {
        { "San Fierro", { -2000, 200 } }, { "Las Venturas", { 2000, 1500 } },
        { "Mount Chiliad", { -2300, -1650 } }, { "Bayside", { -2400, 2350 } } };
    for (const auto& place : places) {
        const float drive = Length(find(GROVE_STREET, place.point, true)), walk = Length(find(GROVE_STREET, place.point, false));
        std::printf("        %s: %.0f m by car, %.0f m on foot\n", place.name, drive, walk);
        Check(walk > 0 && walk <= drive + 1, "route exists, and is not longer when one-way streets are ignored");
    }
    Check(Length(find(GROVE_STREET, GROVE_STREET, true)) < 1, "start equals target");

    std::ifstream file(game + "data\\script\\main.scm", std::ios::binary);
    const std::vector<char> script(std::istreambuf_iterator<char>(file), {});
    const struct { const char* name; uint16_t command; } types[] = {
        { "50 snapshots reachable", 0x958 }, { "50 horseshoes reachable", 0x959 }, { "50 oysters reachable", 0x95A } };
    for (const auto& type : types) {
        const auto pickups = FindPickups(script, type.command);
        const auto reached = std::count_if(pickups.begin(), pickups.end(),
            [&](Point pickup) { return !find(GROVE_STREET, pickup, true).empty(); });
        Check(pickups.size() == 50 && reached == 50, type.name);
    }
    std::printf("        slowest search %.1f ms\n%d failed\n", slowest, failures);
    return failures != 0;
}
