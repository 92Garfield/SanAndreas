#pragma once

#include <string>

// Everything the companion can say, the most urgent first.
enum class TipKind { VehicleFire, Wanted, Health, VehicleDamage, Ammo, Hunger, Collectible, LastOnes, LongWalk, Mission, FollowMe };
constexpr int TIP_COUNT = 11;

struct TipText {
    std::string text;
    std::string offer; // what the horn button does
    bool isOn = true;
    float seconds = 0; // how long it stays
    float repeat = 0;  // minutes before it can come again
};

// The texts in NaviTips.ini, which the player can edit. Knows nothing about the game, so the test can run it.
class TipTexts {
public:
    explicit TipTexts(std::string path) : m_path(std::move(path)) {}

    // Writes the file with the default texts if there is none.
    void CreateIfMissing() const;
    // Reads the file each time, so that changes work at once. Entries that are missing have their default.
    TipText Load(TipKind kind) const;

private:
    std::string m_path;
};

// Puts a value in place of every "%name%".
std::string FillIn(std::string text, const std::string& name, const std::string& value);
