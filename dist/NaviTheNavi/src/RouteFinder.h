#pragma once

#include "StreetGraph.h"

// Finds the shortest way through the street graph (A* search).
class RouteFinder {
public:
    explicit RouteFinder(const StreetGraph& graph) : m_graph(graph) {}

    // Points along the streets, from the street nearest to the start to the one nearest to the target.
    // Empty if there is no way. Height as in StreetGraph::FindSpots.
    std::vector<Point> Find(Point start, const float* startHeight, Point target, bool obeyOneWay);

private:
    std::vector<Point> Search(const StreetSpot& start, const StreetSpot& target, bool obeyOneWay);
    float PartCost(int from, int to, float part, bool obeyOneWay) const;

    const StreetGraph& m_graph;
    std::vector<float> m_cost; // kept between searches to save the allocations
    std::vector<int> m_previous;
};
