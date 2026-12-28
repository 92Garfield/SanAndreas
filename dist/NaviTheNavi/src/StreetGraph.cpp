#include "StreetGraph.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>

namespace {

constexpr int AREA_COUNT  = 64;  // the map is split into 8 x 8 files
constexpr int SPARE_LINKS = 192; // unused entries at the end of some lists in each file

constexpr size_t HEADER_SIZE = 20, NODE_SIZE = 28, LANE_SIZE = 14;

struct AreaFile {
    std::vector<char> bytes;
    uint32_t vehicleNodes = 0, laneCount = 0, linkCount = 0;
    size_t lanes = 0, links = 0, laneIds = 0; // where the lists start
    int firstNode = 0;                        // index of this area's first node in the graph

    template <class T> T Read(size_t offset) const {
        T value;
        std::memcpy(&value, bytes.data() + offset, sizeof(T));
        return value;
    }

    bool Load(const std::string& path) {
        std::ifstream file(path, std::ios::binary);
        bytes.assign(std::istreambuf_iterator<char>(file), {});
        if (bytes.size() < HEADER_SIZE) return false;
        const uint32_t nodeCount = Read<uint32_t>(0);
        vehicleNodes = Read<uint32_t>(4);
        laneCount    = Read<uint32_t>(12);
        linkCount    = Read<uint32_t>(16);
        if (vehicleNodes > nodeCount || std::max({ nodeCount, laneCount, linkCount }) > 0xFFFF) return false;
        lanes   = HEADER_SIZE + nodeCount * NODE_SIZE;
        links   = lanes + laneCount * LANE_SIZE;
        laneIds = links + (linkCount + SPARE_LINKS) * 4;
        return laneIds + linkCount * 2 <= bytes.size();
    }
};

struct RawNode {
    int16_t x, y, z, cost, firstLink;
    uint16_t area, index;
    uint8_t width, group;
    uint32_t flags;

    int LinkCount() const { return flags & 15; }
    bool IsWater() const { return flags >> 7 & 1; }
};
static_assert(sizeof(RawNode) == 20);

RawNode ReadNode(const AreaFile& area, int index) {
    return area.Read<RawNode>(HEADER_SIZE + index * NODE_SIZE + 8); // skips two pointers used in memory
}

} // namespace

float Distance(Point a, Point b) { return std::hypot(a.x - b.x, a.y - b.y); }

bool StreetGraph::Load(const std::string& folder) {
    m_nodes.clear();
    m_links.clear();
    m_islandCount = 0;
    if (!LoadFiles(folder)) {
        m_nodes.clear();
        m_links.clear();
        return false;
    }
    FindIslands();
    return true;
}

bool StreetGraph::LoadFiles(const std::string& folder) {
    std::vector<AreaFile> areas(AREA_COUNT);
    int total = 0;
    for (int i = 0; i < AREA_COUNT; ++i) {
        if (!areas[i].Load(folder + "NODES" + std::to_string(i) + ".DAT")) return false;
        areas[i].firstNode = total;
        total += static_cast<int>(areas[i].vehicleNodes);
    }

    m_nodes.reserve(total);
    for (const AreaFile& area : areas) {
        for (uint32_t i = 0; i < area.vehicleNodes; ++i) {
            const RawNode raw = ReadNode(area, i);
            Node node{ raw.x / 8.0f, raw.y / 8.0f, raw.z / 8.0f, static_cast<int>(m_links.size()), 0, -1 };
            for (int k = 0; k < raw.LinkCount() && !raw.IsWater(); ++k) {
                const int entry = raw.firstLink + k;
                if (entry < 0 || entry >= static_cast<int>(area.linkCount)) return false;

                const auto toArea = area.Read<uint16_t>(area.links + entry * 4);
                const auto toIndex = area.Read<uint16_t>(area.links + entry * 4 + 2);
                if (toArea >= AREA_COUNT || toIndex >= areas[toArea].vehicleNodes) continue;
                const RawNode target = ReadNode(areas[toArea], toIndex);
                if (target.IsWater()) continue;

                // The lane record of a link points at one of its two ends and counts the lanes in both directions.
                const auto laneId = area.Read<uint16_t>(area.laneIds + entry * 2);
                const AreaFile& laneArea = areas[laneId >> 10];
                const uint32_t laneIndex = laneId & 1023;
                if (laneIndex >= laneArea.laneCount) return false;
                const size_t lane = laneArea.lanes + laneIndex * LANE_SIZE;
                const bool pointsAtTarget = laneArea.Read<uint16_t>(lane + 4) == toArea
                                         && laneArea.Read<uint16_t>(lane + 6) == toIndex;
                const auto counts = laneArea.Read<uint8_t>(lane + 11);
                const int lanesForward = pointsAtTarget ? counts >> 3 & 7 : counts & 7;

                const float dx = (target.x - raw.x) / 8.0f, dy = (target.y - raw.y) / 8.0f, dz = (target.z - raw.z) / 8.0f;
                m_links.push_back({ areas[toArea].firstNode + toIndex, std::sqrt(dx * dx + dy * dy + dz * dz), lanesForward == 0 });
                ++node.linkCount;
            }
            m_nodes.push_back(node);
        }
    }
    return true;
}

void StreetGraph::FindIslands() {
    std::vector<int> open;
    for (int start = 0; start < static_cast<int>(m_nodes.size()); ++start) {
        if (m_nodes[start].island >= 0 || !m_nodes[start].linkCount) continue;
        m_nodes[start].island = m_islandCount;
        open.push_back(start);
        while (!open.empty()) {
            const int node = open.back();
            open.pop_back();
            for (int i = 0; i < m_nodes[node].linkCount; ++i) {
                const int next = LinksOf(node)[i].to;
                if (m_nodes[next].island >= 0) continue;
                m_nodes[next].island = m_islandCount;
                open.push_back(next);
            }
        }
        ++m_islandCount;
    }
}

const StreetGraph::Link* StreetGraph::FindLink(int from, int to) const {
    const Link* first = LinksOf(from);
    const Link* last = first + m_nodes[from].linkCount;
    const Link* found = std::find_if(first, last, [to](const Link& link) { return link.to == to; });
    return found == last ? nullptr : found;
}

std::vector<StreetSpot> StreetGraph::FindSpots(Point position, const float* height) const {
    std::vector<StreetSpot> spots(m_islandCount);
    std::vector<float> best(m_islandCount, 1e18f);
    for (int from = 0; from < static_cast<int>(m_nodes.size()); ++from) {
        const Node& a = m_nodes[from];
        for (int i = 0; i < a.linkCount; ++i) {
            const int to = LinksOf(from)[i].to;
            if (to < from && FindLink(to, from)) continue; // seen from the other end
            const Node& b = m_nodes[to];
            const float dx = b.x - a.x, dy = b.y - a.y, square = dx * dx + dy * dy;
            const float along = square > 0
                ? std::clamp(((position.x - a.x) * dx + (position.y - a.y) * dy) / square, 0.0f, 1.0f) : 0.0f;
            const Point point{ a.x + dx * along, a.y + dy * along };
            const float ex = position.x - point.x, ey = position.y - point.y;
            const float ez = height ? *height - (a.z + (b.z - a.z) * along) : 0.0f;
            const float score = ex * ex + ey * ey + ez * ez * 4.0f; // height counts double
            if (score >= best[a.island]) continue;
            best[a.island] = score;
            spots[a.island] = { from, to, along, point, std::sqrt(ex * ex + ey * ey), a.island };
        }
    }
    std::erase_if(spots, [](const StreetSpot& spot) { return spot.from < 0; });
    return spots;
}
