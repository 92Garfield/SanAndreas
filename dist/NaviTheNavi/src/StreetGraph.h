#pragma once

#include <string>
#include <vector>

struct Point {
    float x = 0, y = 0;
};

float Distance(Point a, Point b);

// The nearest place on a street to some position.
struct StreetSpot {
    int from = -1, to = -1; // the nodes at both ends of the street piece
    float along = 0;        // 0 at "from", 1 at "to"
    Point point;
    float gap = 0;          // distance from the position to the street
    int island = -1;
};

// The whole street network, read from the game's own traffic path files.
// The game keeps only the part around the player in memory, so this is a separate copy.
class StreetGraph {
public:
    struct Node {
        float x, y, z;
        int firstLink, linkCount;
        int island; // nodes with the same number are connected
    };
    struct Link {
        int to;
        float length;
        bool isWrongWay; // against a one-way street
    };

    // The folder has to end in a backslash. Returns false and stays empty if a file is missing or damaged.
    bool Load(const std::string& folder);

    // The nearest street on every island. Pass the height to tell bridges from the streets below them.
    std::vector<StreetSpot> FindSpots(Point position, const float* height = nullptr) const;

    bool IsEmpty() const { return m_nodes.empty(); }
    int GetIslandCount() const { return m_islandCount; }
    const std::vector<Node>& GetNodes() const { return m_nodes; }
    const Link* LinksOf(int node) const { return m_links.data() + m_nodes[node].firstLink; }
    const Link* FindLink(int from, int to) const;

private:
    bool LoadFiles(const std::string& folder);
    void FindIslands();

    std::vector<Node> m_nodes;
    std::vector<Link> m_links;
    int m_islandCount = 0;
};
