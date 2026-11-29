#include "game/GameWorldContext.h"
#include <algorithm>
#include <utility>

namespace game {
    void GameWorldContext::stopSpawning() { spawning_ = false; }
    void GameWorldContext::startSpawning() { spawning_ = true; }
    int GameWorldContext::questionWaiting() {
        return static_cast<int>(
            std::count_if(objects_.people_.begin(), objects_.people_.end(), [](const auto& p) {
                return p->getFollowerState() == objects::QUESTION_WAITING;
            }));
    }
    int GameWorldContext::exclamationWaiting() {
        return static_cast<int>(
            std::count_if(objects_.people_.begin(), objects_.people_.end(), [](const auto& p) {
                return p->getFollowerState() == objects::EXCLAMATION_WAITING;
            }));
    }
    void GameWorldContext::setPersonStates(std::vector<int> states) {
        objects_.people_.clear();
        objects_.pending_.clear();
        for (int state : states) {
            objects_.addPerson()->setFollowerState(static_cast<objects::FOLLOWER_STATES>(state));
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
    void GameWorldContext::saveState() {
        // Follower portion of the original saveState; plants, terrain, and
        // original serialized save file remain to be reconstructed.
        data_.clearFollowers();
        for (const auto& p : objects_.people_) {
            if (p->markedForDelete_)
                continue;
            PersistentData::FollowerState state;
            state.state = static_cast<int>(p->followerState_);
            state.questionID = p->questionID_;
            state.category = p->category_;
            state.denomination = p->denomSize_;
            state.timestamp = p->birthTime_;
            state.field1dc = p->field1dc_;
            state.name = p->name_;
            state.partnerName = p->partnerName_;
            data_.pushFollower(std::move(state));
        }
    }
} // namespace game
