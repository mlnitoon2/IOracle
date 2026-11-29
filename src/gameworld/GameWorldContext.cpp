#include "game/GameWorldContext.h"
#include <algorithm>
#include <utility>

namespace game {
    void GameWorldContext::stopSpawning() { spawning_ = false; }
    void GameWorldContext::startSpawning() { spawning_ = true; }
    int GameWorldContext::questionWaiting() {
        return static_cast<int>(std::count_if(people_.begin(), people_.end(), [](const auto& p) {
            return p.getFollowerState() == objects::QUESTION_WAITING;
        }));
    }
    int GameWorldContext::exclamationWaiting() {
        return static_cast<int>(std::count_if(people_.begin(), people_.end(), [](const auto& p) {
            return p.getFollowerState() == objects::EXCLAMATION_WAITING;
        }));
    }
    void GameWorldContext::setPersonStates(std::vector<int> states) {
        people_.clear();
        for (int state : states) {
            people_.emplace_back();
            people_.back().setFollowerState(static_cast<objects::FOLLOWER_STATES>(state));
        }
    }
    void GameWorldContext::checkForNewQuestions() {
        questionsAvailable_ = data_.questionSize() > 0;
    }
    bool GameWorldContext::outOfStuffToDo() {
        if (questionsAvailable_ || exclamationWaiting() || questionWaiting())
            return false;
        toolBox_.setStoryLock(false);
        return true;
    }
} // namespace game
