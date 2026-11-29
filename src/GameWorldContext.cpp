#include "game/GameWorldContext.h"
#include <algorithm>
#include <utility>

namespace game {
    void GameWorldContext::stopSpawning() { spawning_ = false; }
    void GameWorldContext::startSpawning() { spawning_ = true; }
    int GameWorldContext::questionWaiting() {
        return static_cast<int>(std::count(personStates_.begin(), personStates_.end(), 1));
    }
    int GameWorldContext::exclamationWaiting() {
        return static_cast<int>(std::count(personStates_.begin(), personStates_.end(), 4));
    }
    void GameWorldContext::setPersonStates(std::vector<int> states) {
        personStates_ = std::move(states);
    }
}
