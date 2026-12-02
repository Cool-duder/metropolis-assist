// Metropolis Assist — click-timing assist for "Metropolis" by KZLR (ID 144560194)
//
// Gimmick: the cube has a blue orb attached for the whole level, so EVERY press does
// something (jump on ground, gravity flip in the air). That means a generic "buffer until
// the click would work" doesn't apply here: a click always works, it just has to land on
// the right tick. So this mod snaps clicks onto known-good timings instead:
//
//   RECORD mode: beat the level once (practice mode is fine). Every press is logged by the
//                player's X position. When you respawn at a checkpoint, presses after that
//                checkpoint are thrown away, so the saved list is exactly your clean path.
//   ASSIST mode: when you press up to N ticks EARLY for a recorded click, the press is held
//                and fired on the exact tick. Presses that aren't near a target, and late
//                presses, pass straight through untouched.
//
// The physics runs at 240 ticks/sec, so the maximum added delay is window/240 s
// (4 ticks = ~16.7 ms).

#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

#include <algorithm>
#include <vector>

using namespace geode::prelude;

static constexpr int METROPOLIS_ID = 144560194;

namespace {

struct AssistState {
    std::vector<float> targets;    // recorded click X positions, sorted
    std::vector<float> recording;  // presses captured during the current record run
    size_t nextTarget = 0;

    bool pendingPress = false;     // an early press we're holding back
    float pendingX = 0.f;          // X where it should fire
    bool pendingRelease = false;   // released before the held press fired

    bool injecting = false;        // true while we call handleButton ourselves
    float prevX = 0.f;
    float dx = 0.f;                // X distance per physics tick (tracks speed portals)

    void resetRun() {
        nextTarget = 0;
        pendingPress = false;
        pendingRelease = false;
        prevX = 0.f;
        dx = 0.f;
    }
} g;

// Stored in the mod's saved values (no file paths needed: Geode v6 swapped
// std::filesystem for its own fs types).
void loadTargets() {
    g.targets = Mod::get()->getSavedValue<std::vector<float>>("metropolis-targets", {});
    std::sort(g.targets.begin(), g.targets.end());
}

void saveTargets(std::vector<float> xs) {
    std::sort(xs.begin(), xs.end());
    Mod::get()->setSavedValue("metropolis-targets", xs);
    g.targets = std::move(xs);
}

bool enabled() { return Mod::get()->getSettingValue<bool>("enabled"); }
bool recordMode() { return Mod::get()->getSettingValue<std::string>("mode") == "record"; }
int windowTicks() { return static_cast<int>(Mod::get()->getSettingValue<int64_t>("window-ticks")); }

bool activeIn(PlayLayer* pl) {
    return pl && enabled() && pl->m_level && pl->m_level->m_levelID.value() == METROPOLIS_ID;
}

// Skip any targets the player has already passed.
void skipPassedTargets(float x) {
    float slack = g.dx * 0.5f;
    while (g.nextTarget < g.targets.size() && g.targets[g.nextTarget] < x - slack) {
        g.nextTarget++;
    }
}

} // namespace

class $modify(MAPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        g.resetRun();
        g.recording.clear();
        if (activeIn(this)) {
            loadTargets();
            if (!recordMode() && g.targets.empty()) {
                Notification::create("Metropolis Assist: no recorded run yet, switch to Record mode first",
                                     NotificationIcon::Warning)->show();
            }
        }
        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        if (!activeIn(this)) return;
        g.resetRun();
        float x = m_player1->getPositionX();
        g.prevX = x;

        if (recordMode()) {
            if (m_isPracticeMode) {
                // Respawned at a checkpoint: drop everything recorded past it.
                std::erase_if(g.recording, [x](float rx) { return rx >= x; });
            } else {
                g.recording.clear();
            }
        }
    }

    void levelComplete() {
        if (activeIn(this) && recordMode() && !g.recording.empty()) {
            saveTargets(g.recording);
            Notification::create(
                fmt::format("Metropolis Assist: saved {} clicks. Switch to Assist mode.", g.targets.size()),
                NotificationIcon::Success)->show();
        }
        PlayLayer::levelComplete();
    }
};

class $modify(MAGameLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        auto pl = PlayLayer::get();
        if (g.injecting || button != 1 || !isPlayer1 || !activeIn(pl)) {
            return GJBaseGameLayer::handleButton(down, button, isPlayer1);
        }

        float x = pl->m_player1->getPositionX();

        if (recordMode()) {
            if (down) g.recording.push_back(x);
            return GJBaseGameLayer::handleButton(down, button, isPlayer1);
        }

        // ---- Assist mode ----
        if (down) {
            if (g.pendingPress) return;  // already holding one, swallow the duplicate
            skipPassedTargets(x);
            if (g.nextTarget < g.targets.size() && g.dx > 0.f) {
                float ticksEarly = (g.targets[g.nextTarget] - x) / g.dx;
                if (ticksEarly > 0.5f && ticksEarly <= static_cast<float>(windowTicks())) {
                    g.pendingPress = true;
                    g.pendingX = g.targets[g.nextTarget];
                    return;  // hold it; PlayerObject::update fires it on the right tick
                }
            }
            return GJBaseGameLayer::handleButton(down, button, isPlayer1);
        }

        // Release
        if (g.pendingPress) {
            g.pendingRelease = true;  // deliver right after the held press fires
            return;
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }
};

class $modify(MAPlayer, PlayerObject) {
    void update(float dt) {
        PlayerObject::update(dt);

        auto pl = PlayLayer::get();
        if (!activeIn(pl) || this != pl->m_player1) return;

        float x = this->getPositionX();
        if (x > g.prevX) g.dx = x - g.prevX;
        g.prevX = x;

        if (!g.pendingPress) return;

        // Fire when the player reaches the recorded X (same X a perfect click would see
        // at the start of the next tick).
        if (x + g.dx * 0.5f >= g.pendingX) {
            g.injecting = true;
            pl->handleButton(true, 1, true);
            if (g.pendingRelease) pl->handleButton(false, 1, true);
            g.injecting = false;

            g.pendingPress = false;
            g.pendingRelease = false;
            g.nextTarget++;
        }
    }
};
