#include "RouteFinder.h"

#include <algorithm>
#include <cmath>
#include <queue>

namespace {

// Not a ban: a few places can only be reached or left against a one-way street.
constexpr float WRONG_WAY_FACTOR = 20.0f;
constexpr float UNREACHED = 1e18f;

float LinkCost(const StreetGraph::Link& link, bool obeyOneWay) {
    return obeyOneWay && link.isWrongWay ? link.length * WRONG_WAY_FACTOR : link.length;
}

} // namespace

std::vector<Point> RouteFinder::Find(Point start, const float* startHeight, Point target, bool obeyOneWay) {
    if (m_graph.IsEmpty()) return {};
    // Both ends have to be on the same island. Take the one that needs the least driving off the streets.
    const std::vector<StreetSpot> starts = m_graph.FindSpots(start, startHeight), targets = m_graph.FindSpots(target);
    const StreetSpot *bestStart = nullptr, *bestTarget = nullptr;
    float bestGap = UNREACHED;
    for (const StreetSpot& a : starts) {
        for (const StreetSpot& b : targets) {
            if (a.island != b.island || a.gap + b.gap >= bestGap) continue;
            bestGap = a.gap + b.gap;
            bestStart = &a;
            bestTarget = &b;
        }
    }
    return bestStart ? Search(*bestStart, *bestTarget, obeyOneWay) : std::vector<Point>();
}

// The cost of driving a part (0 to 1) of the street piece between two neighbouring nodes.
float RouteFinder::PartCost(int from, int to, float part, bool obeyOneWay) const {
    const StreetGraph::Link* link = m_graph.FindLink(from, to);
    return link ? LinkCost(*link, obeyOneWay) * part : UNREACHED;
}

std::vector<Point> RouteFinder::Search(const StreetSpot& start, const StreetSpot& target, bool obeyOneWay) {
    const auto& nodes = m_graph.GetNodes();
    const int goal = static_cast<int>(nodes.size()); // an extra node for the target, which lies between two others
    m_cost.assign(goal + 1, UNREACHED);
    m_previous.assign(goal + 1, -1);

    struct Entry {
        float estimate, cost;
        int node;
        bool operator<(const Entry& other) const { return estimate > other.estimate; } // cheapest first
    };
    std::priority_queue<Entry> open;
    const auto reach = [&](int node, float cost, int previous) {
        if (cost >= m_cost[node]) return;
        m_cost[node] = cost;
        m_previous[node] = previous;
        const float rest = node == goal ? 0.0f : Distance({ nodes[node].x, nodes[node].y }, target.point);
        open.push({ cost + rest, cost, node });
    };

    reach(start.from, PartCost(start.to, start.from, start.along, obeyOneWay), -1);
    reach(start.to, PartCost(start.from, start.to, 1 - start.along, obeyOneWay), -1);
    if (start.from == target.from && start.to == target.to) { // both on the same street piece
        const float part = target.along - start.along;
        reach(goal, part >= 0 ? PartCost(start.from, start.to, part, obeyOneWay)
                              : PartCost(start.to, start.from, -part, obeyOneWay), -1);
    }

    while (!open.empty()) {
        const Entry entry = open.top();
        open.pop();
        if (entry.node == goal) break;
        if (entry.cost > m_cost[entry.node]) continue; // a cheaper way was found meanwhile
        const StreetGraph::Link* links = m_graph.LinksOf(entry.node);
        for (int i = 0; i < nodes[entry.node].linkCount; ++i)
            reach(links[i].to, entry.cost + LinkCost(links[i], obeyOneWay), entry.node);
        if (entry.node == target.from)
            reach(goal, entry.cost + PartCost(target.from, target.to, target.along, obeyOneWay), entry.node);
        if (entry.node == target.to)
            reach(goal, entry.cost + PartCost(target.to, target.from, 1 - target.along, obeyOneWay), entry.node);
    }
    if (m_cost[goal] >= UNREACHED) return {};

    std::vector<Point> route{ target.point };
    for (int node = m_previous[goal]; node >= 0; node = m_previous[node])
        route.push_back({ nodes[node].x, nodes[node].y });
    route.push_back(start.point);
    std::reverse(route.begin(), route.end());
    return route;
}
