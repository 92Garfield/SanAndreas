#include "TipTexts.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <fstream>

namespace {

struct Default {
    const char *section, *when, *text, *offer;
    int seconds, repeat;
};

constexpr std::array<Default, TIP_COUNT> DEFAULTS{ { // same order as TipKind
    { "Vehicle fire", "Your vehicle is burning", "It's on fire! Get out, it's going to blow!", "", 5, 1 },
    { "Wanted", "You get your first wanted star", "It seems you have committed a crime. Go to a Pay'n'Spray.", "show me the closest one", 10, 0 },
    { "Health", "Less than 30% health", "You're hurt. Get something to eat.", "show me the closest food", 10, 4 },
    { "Vehicle damage", "Your car or motorbike is badly damaged", "This one won't last much longer. A Pay'n'Spray can fix it.", "show me the closest one", 10, 5 },
    { "Ammo", "The weapon in your hands is almost empty", "You're running low on ammo.", "show me the closest Ammu-Nation", 10, 8 },
    { "Hunger", "You have not eaten for 36 game hours", "You haven't eaten for ages. Let's find some food.", "show me the closest food", 10, 10 },
    { "Collectible", "A tag, snapshot, horseshoe or oyster within 60 m", "There's something hidden close by. It belongs to the %type%.", "lead me to it", 10, 3 },
    { "Last ones", "Five or fewer of one type are left", "Almost done with the %type%. Left to find: %count%", "lead me to the closest one", 10, 30 },
    { "Long walk", "On foot, and your marker is more than 500 m away", "That's %distance% m to walk. Better find a car first.", "", 7, 10 },
    { "Mission", "No mission for 15 minutes", "Someone has work for you.", "show me the closest mission", 10, 15 },
    { "Follow me", "After you press the horn button", "Follow me!", "", 3, 0 },
} };

} // namespace

void TipTexts::CreateIfMissing() const {
    if (GetFileAttributesA(m_path.c_str()) != INVALID_FILE_ATTRIBUTES) return;
    std::ofstream file(m_path);
    file << "; What the navi says. Changes work at once, without restarting the game.\n"
            ";\n"
            "; Text     what she says, up to 250 characters\n"
            "; Offer    what the horn button does. This changes only the words\n"
            "; On       0 switches the tip off\n"
            "; Seconds  how long the box stays\n"
            "; Repeat   minutes before the same tip can come again\n"
            ";\n"
            "; %type%, %count% and %distance% are filled in by the mod, only in the tips that have them below.\n"
            "; Delete this file to get the original texts back at the next start.\n";
    for (const Default& tip : DEFAULTS) {
        file << "\n; " << tip.when << "\n[" << tip.section << "]\nText=" << tip.text << '\n';
        if (*tip.offer) file << "Offer=" << tip.offer << '\n';
        file << "On=1\nSeconds=" << tip.seconds << "\nRepeat=" << tip.repeat << '\n';
    }
}

TipText TipTexts::Load(TipKind kind) const {
    const Default& tip = DEFAULTS[static_cast<int>(kind)];
    const auto readText = [&](const char* key, const char* otherwise) {
        char buffer[251] = {}; // the game's font functions cannot take much more
        GetPrivateProfileStringA(tip.section, key, otherwise, buffer, sizeof(buffer), m_path.c_str());
        std::string text = buffer;
        std::replace(text.begin(), text.end(), '~', '-'); // starts a command in the game's texts
        return text;
    };
    const auto readNumber = [&](const char* key, int otherwise) {
        return static_cast<int>(GetPrivateProfileIntA(tip.section, key, otherwise, m_path.c_str()));
    };
    TipText result;
    result.text = readText("Text", tip.text);
    result.offer = *tip.offer ? readText("Offer", tip.offer) : "";
    result.isOn = readNumber("On", 1) != 0 && !result.text.empty();
    result.seconds = static_cast<float>(std::clamp(readNumber("Seconds", tip.seconds), 1, 60));
    result.repeat = static_cast<float>(std::clamp(readNumber("Repeat", tip.repeat), 0, 1440));
    return result;
}

std::string FillIn(std::string text, const std::string& name, const std::string& value) {
    const std::string mark = "%" + name + "%";
    for (size_t at = text.find(mark); at != std::string::npos; at = text.find(mark, at + value.size()))
        text.replace(at, mark.size(), value);
    return text;
}
