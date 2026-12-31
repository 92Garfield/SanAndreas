#pragma once

#include "Collectibles.h"
#include "StreetGraph.h"
#include "TipTexts.h"

#include <CRGBA.h>
#include <CVector.h>

#include <array>
#include <functional>
#include <string>

class Navigator;

// Decides when the companion has something to say, and draws its text box below the wanted stars.
class Tips {
public:
    explicit Tips(Navigator& navigator);

    // Call once per frame, before the navigator and the companion are updated.
    void Update(bool isEnabled);
    bool IsTalking() const { return m_secondsLeft > 0; }
    // Call while the HUD is drawn. Takes the companion's place on the screen.
    void Draw(Point speaker, const CRGBA& colour) const;

    // Where on the screen the companion is while it talks, in pixels.
    static Point GetSpeakerPlace();

private:
    using Check = std::function<bool()>;
    // Where the horn button leads to, and what ends it besides getting there.
    struct Errand {
        CVector place;
        bool isExact = false; // the place itself is the target, and not the area around it
        Check isDone;
    };

    void WatchWantedLevel();
    void LookAround();
    void CheckVehicle();
    void CheckPlayer();
    void CheckCollectibles();
    void CheckMissions();
    void CheckWalk();

    bool MaySay(TipKind kind) const;
    void Say(TipKind kind, const Errand* errand = nullptr, const std::string& type = "", int number = 0);
    // Says it with the way to the closest of these map icons, or without a way if there is none.
    void SayWithIcon(TipKind kind, const std::vector<int>& sprites, Check isDone);
    void AcceptOffer();
    void WatchErrand();

    Navigator& m_navigator;
    TipTexts m_texts;

    TipKind m_kind = TipKind::FollowMe; // the current or last one
    std::string m_text, m_offer;
    float m_secondsLeft = 0;
    Errand m_offered;

    double m_clock = 0;        // seconds of play
    double m_nextLook = 0;
    double m_quietUntil = 0;   // for everything that is not urgent
    double m_lastMission = 0;  // when the player was last on one
    std::array<double, TIP_COUNT> m_nextTime{}; // of every kind
    unsigned m_wantedLevel = 0;

    Errand m_errand;
    int m_marker = 0;          // the map marker of the errand, 0 for none
};
