#include "game/GameWorldContext.h"
#include <algorithm>
#include <utility>
#include <stdexcept>
#include <set>
#include <cmath>

namespace game {
    void GameWorldContext::setQuestionCost(int cost) {
        if (cost < 0)
            throw std::invalid_argument("Negative question cost");
        questionCost_ = cost;
    }
    void GameWorldContext::stopSpawning() { spawning_ = false; }
    void GameWorldContext::startSpawning() { startSpawning(false); }
    void GameWorldContext::startSpawning(bool firstOnly) {
        firstQuestionOnly_ = firstOnly;
        spawning_ = !firstOnly || questionWaiting() == 0;
        // First eligible question spawns on the next simulation tick.
        questionSpawnElapsed_ = .25f;
    }
    int GameWorldContext::questionWaiting() {
        return static_cast<int>(
            std::count_if(objects_.people_.begin(), objects_.people_.end(), [](const auto& p) {
                return !p->markedForDelete_ && p->getFollowerState() == objects::QUESTION_WAITING;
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
        // In-memory snapshots; original disk serializer is still pending.
        data_.plants.clear();
        for (const auto& plant : objects_.plants_)
            data_.plants.push_back(plant->state());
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
            if (row[0] < 0 || row[2] < 1 || row[2] > 5 || row[3] < -1 || row[3] > 2 ||
                !seen.insert(row[0]).second)
                throw std::invalid_argument("Invalid prediction history");
        }
        // Refreshing identical SQL rows must not rebuild or despawn the world.
        if (historyLoaded_ && rows == predictionHistory_)
            return;
        std::vector<std::unique_ptr<objects::PersonObject>> liveQuestioners;
        for (auto& person : objects_.people_) {
            if (person->getFollowerState() == objects::QUESTION_WAITING &&
                !person->markedForDelete_ && !seen.count(person->questionID_) &&
                std::any_of(activeQuestioners_.begin(), activeQuestioners_.end(),
                            [&](auto q) { return q.first == person->questionID_; }))
                liveQuestioners.push_back(std::move(person));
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
            } else if (outcome == 2) {
                questioner->setFollowerState(objects::EXCLAMATION_WAITING);
                questioner->setExclamationMarkVisible(true);
            } else {
                // Original questioner.lua waits for an answer after the wager.
                questioner->setFollowerState(static_cast<objects::FOLLOWER_STATES>(2));
            }
        }
        objects_.tick(0);
        for (auto& person : liveQuestioners)
            objects_.people_.push_back(std::move(person));
        predictionHistory_ = rows;
        historyLoaded_ = true;
        saveState();
    }
    bool GameWorldContext::addTemporaryPlant(int type, int x, int y) {
        return objects_.addPlant(
                   "sprite_sheet_anim/Plants/plant" + std::to_string(type + 1) + ".xml", x, y, type,
                   static_cast<int>(objects_.plants_.size()), true, data_, toolBox_) != nullptr;
    }
    void GameWorldContext::cancelPlant() { objects_.cancelTempObject(); }
    bool GameWorldContext::acceptPlant(int price) {
        if (!objects_.acceptTempObject(price, data_))
            return false;
        saveState();
        return true;
    }
    void GameWorldContext::restorePlants(const std::vector<PersistentData::PlantState>& states,
                                         int rubies) {
        if (states.size() > 64 || rubies < 0)
            throw std::invalid_argument("Invalid plant save");
        // Validate the entire saved sequence in an independent container.
        objects::ObjectContainer next;
        for (const auto& p : states) {
            if (p.nextRuby < 0 || p.nextRuby > INT32_MAX)
                throw std::invalid_argument("Invalid ruby deadline");
            auto* plant = next.addPlant(
                "sprite_sheet_anim/Plants/plant" + std::to_string(p.type + 1) + ".xml", p.x, p.y,
                p.type, static_cast<int>(next.plants_.size()), false, data_, toolBox_);
            if (!plant)
                throw std::invalid_argument("Invalid saved plant placement");
            plant->setNextRubySpawn(static_cast<int>(p.nextRuby));
            if (p.rubyVisible)
                plant->ruby().enable(true);
            next.expandWorld();
        }
        objects_.plants_ = std::move(next.plants_);
        objects_.land_ = std::move(next.land_);
        objects_.recalculateEdges();
        objects_.cancelTempObject();
        data_.setRubies(rubies);
        saveState();
    }
    void GameWorldContext::tickPlants(float delta) {
        objects_.plantLove = 0;
        for (auto& plant : objects_.plants_) {
            plant->tick(delta);
            objects_.plantLove += data_.getPlantStoreInfo(plant->state().type).l;
        }
    }
    void GameWorldContext::syncQuestioners(const std::vector<std::pair<int, int>>& active) {
        // De-duplicate server rows without reordering existing entities.
        std::vector<std::pair<int, int>> next;
        std::set<int> seen;
        for (auto q : active)
            if (seen.insert(q.first).second)
                next.push_back(q);
        if (next == activeQuestioners_)
            return;
        activeQuestioners_ = std::move(next);
        for (auto& person : objects_.people_) {
            if (person->getFollowerState() != objects::QUESTION_WAITING)
                continue;
            if (std::none_of(activeQuestioners_.begin(), activeQuestioners_.end(),
                             [&](const auto& q) { return q.first == person->questionID_; }))
                objects_.removePerson(person.get());
        }
        // An unanswered tutorial follower may expire while the player reads
        // the help screen. The next real catalog question replaces it.
        if (firstQuestionOnly_ && questionWaiting() == 0 && !activeQuestioners_.empty()) {
            spawning_ = true;
            questionSpawnElapsed_ = .25f;
        }
    }
    void GameWorldContext::tick(float delta) {
        if (!std::isfinite(delta) || delta < 0)
            return;
        objects_.tick(delta);
        tickPlants(delta);
        objects_.moveFollowers(delta);
        if (!spawning_)
            return;
        questionSpawnElapsed_ += delta;
        // The original pops one queued ID and disarms the spawn gate.
        // The portable scheduler rearms at .25s until the displayed cap.
        if (questionSpawnElapsed_ < .25f)
            return;
        questionSpawnElapsed_ = 0;
        for (auto [qid, category] : activeQuestioners_) {
            if (objects_.findPersonByQID(qid))
                continue;
            if (questionWaiting() >= 12 || objects_.population() >= objects_.maxNumPeople(data_))
                break;
            auto* p = objects_.addQuestionPerson(qid, objects::QUESTION_WAITING);
            p->setCategory(category);
            p->setQuestionMarkVisible(true);
            objects_.moveFollowers(0);
            data_.removeQuestionID(qid);
            checkForNewQuestions();
            if (firstQuestionOnly_)
                stopSpawning();
            break;
        }
    }
} // namespace game
