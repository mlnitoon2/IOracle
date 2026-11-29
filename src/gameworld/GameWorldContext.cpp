#include "game/GameWorldContext.h"
#include <algorithm>
#include <utility>
#include <stdexcept>
#include <set>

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
    void GameWorldContext::restorePredictions(const std::vector<std::array<int, 4>>& rows) {
        // Replay immutable local predictions in answer activation order.
        // This is a migration/testing adapter until original disk saves work.
        std::set<int> seen;
        for (const auto& row : rows) {
            if (row[0] < 0 || row[2] < 1 || row[2] > 5 || row[3] < -1 || row[3] > 1 ||
                !seen.insert(row[0]).second)
                throw std::invalid_argument("Invalid prediction history");
        }
        data_.setSelectedEntity(nullptr);
        objects_.people_.clear();
        objects_.pending_.clear();
        objects_.spawnElapsed_ = 0;
        objects_.denomElapsed_ = 0;
        for (const auto& row : rows) {
            int qid = row[0], wager = row[2], outcome = row[3];
            auto category = static_cast<objects::CATEGORIES>(row[1]);
            auto* questioner = objects_.addQuestionPerson(qid, objects::QUESTION_WAITING);
            questioner->setCategory(row[1]);
            if (outcome == 1) {
                objects_.addPeople(qid, category, 2 * wager - 1);
                for (int i = 0; i < 2 * wager - 1; ++i)
                    objects_.tick(.26f);
            } else if (outcome == -1) {
                objects_.removePeople(category, wager - 1);
                objects_.removePerson(questioner);
                objects_.tick(0);
            } else {
                // Original questioner.lua waits for an answer after the wager.
                questioner->setFollowerState(static_cast<objects::FOLLOWER_STATES>(2));
            }
        }
        objects_.tick(0);
        saveState();
    }
} // namespace game
