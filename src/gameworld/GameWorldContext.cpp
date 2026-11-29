#include "game/GameWorldContext.h"
#include <algorithm>
#include <utility>
#include <stdexcept>
#include <set>
#include <cmath>
#include <map>
#include <sstream>
#include <iomanip>
#include <limits>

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
                return !p->markedForDelete_ &&
                       p->getFollowerState() == objects::EXCLAMATION_WAITING;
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
    void GameWorldContext::restorePredictions(const std::vector<std::array<int, 4>>& rows,
                                              bool animateNewRewards) {
        // Replay immutable local predictions in answer activation order.
        // This is a migration/testing adapter until original disk saves work.
        std::set<int> seen;
        for (const auto& row : rows) {
            if (row[0] < 0 || row[1] < 0 || row[1] > 5 || row[2] < 1 || row[2] > 5 || row[3] < -1 ||
                row[3] > 2 || !seen.insert(row[0]).second)
                throw std::invalid_argument("Invalid prediction history");
        }
        if (historyLoaded_ && rows == predictionHistory_)
            return;
        // The local DB is the ledger of prediction events. Apply only new
        // transitions, retaining existing people, relationships and children.
        std::map<int, std::array<int, 4>> old, current;
        for (auto row : predictionHistory_)
            old.emplace(row[0], row);
        for (auto row : rows)
            current.emplace(row[0], row);
        for (const auto& [id, row] : old) {
            auto it = current.find(id);
            if (it == current.end() || it->second[1] != row[1] || it->second[2] != row[2] ||
                ((row[3] == 1 || row[3] == -1) && it->second[3] != row[3]) ||
                (row[3] == 2 && it->second[3] == 0))
                throw std::invalid_argument("Inconsistent prediction history");
        }
        data_.setSelectedEntity(nullptr);
        for (const auto& row : rows) {
            int qid = row[0], wager = row[2], outcome = row[3];
            auto it = old.find(qid);
            if (it != old.end() && it->second[3] == outcome)
                continue;
            auto category = static_cast<objects::CATEGORIES>(row[1]);
            auto* questioner = objects_.findPersonByQID(qid);
            if (!questioner) {
                questioner = objects_.addQuestionPerson(qid, objects::QUESTION_WAITING);
                if (historyLoaded_)
                    questioner->birthTime_ = static_cast<int>(
                        std::min<std::int64_t>(INT32_MAX, toolBox_.getServerTime()));
            }
            questioner->setCategory(row[1]);
            questioner->setQuestionMarkVisible(false);
            questioner->setExclamationMarkVisible(false);
            auto settle = [&](bool correct) {
                if (liveWagerRule_)
                    return liveWagerRule_(questioner->visual().runtimeID, wager, correct);
                return wagerRule_ ? wagerRule_(wager, correct)
                       : correct  ? 2 * wager - 1
                                  : wager - 1;
            };
            if (outcome == 1) {
                const int count = settle(true);
                objects_.addPeople(qid, category, count);
                // Historical database-only migrations settle immediately.
                // Live results retain the original quarter-second spawn queue.
                if (!animateNewRewards || !historyLoaded_)
                    for (int i = 0; i < count; ++i)
                        objects_.tick(.26f);
            } else if (outcome == -1) {
                objects_.removePeople(category, settle(false));
                objects_.removePerson(questioner);
                objects_.tick(0);
            } else if (outcome == 2) {
                questioner->setFollowerState(objects::EXCLAMATION_WAITING);
                questioner->setExclamationMarkVisible(true);
            } else
                questioner->setFollowerState(static_cast<objects::FOLLOWER_STATES>(2));
        }
        objects_.tick(0);
        predictionHistory_ = rows;
        historyLoaded_ = true;
        saveState();
    }
    std::string GameWorldContext::savePopulation() const {
        if (!historyLoaded_)
            return {};
        std::ostringstream out;
        out << "IORACLE_POPULATION_3 " << nextBirth_ << ' ' << predictionHistory_.size() << '\n';
        for (const auto& row : predictionHistory_)
            out << row[0] << ' ' << row[1] << ' ' << row[2] << ' ' << row[3] << '\n';
        std::vector<const objects::PersonObject*> people;
        for (const auto& p : objects_.people_)
            if (!p->markedForDelete_ && p->followerState_ != objects::QUESTION_WAITING)
                people.push_back(p.get());
        std::map<const objects::PersonObject*, int> indices;
        for (size_t i = 0; i < people.size(); ++i)
            indices.emplace(people[i], static_cast<int>(i));
        out << people.size() << '\n';
        for (const auto* p : people) {
            auto mate = indices.find(p->soulMate_);
            out << int(p->followerState_) << ' ' << p->questionID_ << ' ' << p->category_ << ' '
                << p->denomSize_ << ' ' << p->birthTime_ << ' ' << p->field1dc_ << ' ' << p->x_
                << ' ' << p->y_ << ' ' << int(p->placed_) << ' '
                << (mate == indices.end() ? -1 : mate->second) << ' ' << std::quoted(p->name_)
                << ' ' << std::quoted(p->partnerName_) << ' ' << p->anniversary_ << '\n';
        }
        out << objects_.pending_.size() << '\n';
        for (const auto& p : objects_.pending_)
            out << int(p.category) << ' ' << p.x << ' ' << p.y << ' ' << p.nameSeed << ' '
                << p.birth << '\n';
        return out.str();
    }
    void GameWorldContext::loadPopulation(const std::string& snapshot) {
        if (snapshot.size() > 16 * 1024 * 1024)
            throw std::invalid_argument("Population save too large");
        std::istringstream in(snapshot);
        std::string magic;
        std::int64_t deadline;
        size_t count;
        if (!(in >> magic >> deadline >> count) ||
            (magic != "IORACLE_POPULATION_1" && magic != "IORACLE_POPULATION_2" &&
             magic != "IORACLE_POPULATION_3") ||
            deadline < 0 || count > 100000)
            throw std::invalid_argument("Invalid population save header");
        std::vector<std::array<int, 4>> history;
        std::map<int, std::array<int, 4>> byID;
        for (size_t i = 0; i < count; ++i) {
            std::array<int, 4> row;
            if (!(in >> row[0] >> row[1] >> row[2] >> row[3]) || row[0] < 0 || row[1] < 0 ||
                row[1] > 5 || row[2] < 1 || row[2] > 5 || row[3] < -1 || row[3] > 2 ||
                !byID.emplace(row[0], row).second)
                throw std::invalid_argument("Invalid saved prediction");
            history.push_back(row);
        }
        if (!(in >> count) || count > 100000)
            throw std::invalid_argument("Invalid follower count");
        objects::ObjectContainer next;
        std::vector<int> mates;
        std::set<int> waiting;
        for (size_t i = 0; i < count; ++i) {
            int state, qid, category, denom, birth, relation, x, y, placed, mate;
            std::string name, partner;
            if (!(in >> state >> qid >> category >> denom >> birth >> relation >> x >> y >>
                  placed >> mate >> std::quoted(name) >> std::quoted(partner)) ||
                (state != 0 && state != 2 && state != 4) || category < 0 || category > 5 ||
                (denom != 1 && denom != 10 && denom != 100 && denom != 1000) || birth < 0 ||
                relation < 0 || relation > 5 || x < 0 || x >= 32 || y < 0 || y >= 32 ||
                (placed != 0 && placed != 1) || mate < -1 || mate >= static_cast<int>(count) ||
                mate == static_cast<int>(i) || name.size() > 255 || partner.size() > 255)
                throw std::invalid_argument("Invalid saved follower");
            if (state == 0
                    ? qid != -1
                    : (!byID.count(qid) || byID.at(qid)[1] != category ||
                       byID.at(qid)[3] != (state == 2 ? 0 : 2) || !waiting.insert(qid).second))
                throw std::invalid_argument("Invalid saved follower prediction");
            std::int64_t anniversary = 0;
            if (magic != "IORACLE_POPULATION_1" && (!(in >> anniversary) || anniversary < 0))
                throw std::invalid_argument("Invalid anniversary");
            auto* p = next.addFollower(static_cast<objects::CATEGORIES>(category), denom, birth,
                                       name, partner, relation);
            p->anniversary_ = anniversary;
            p->questionID_ = qid;
            p->setFollowerState(static_cast<objects::FOLLOWER_STATES>(state));
            p->setExclamationMarkVisible(state == 4);
            p->x_ = x;
            p->y_ = y;
            p->px_ = float(x);
            p->py_ = float(y);
            p->placed_ = bool(placed);
            mates.push_back(mate);
        }
        if (magic == "IORACLE_POPULATION_3") {
            size_t queued;
            if (!(in >> queued) || queued > 100000)
                throw std::invalid_argument("Invalid queued follower count");
            for (size_t i = 0; i < queued; ++i) {
                int category, x, y, birth;
                std::uint64_t seed;
                if (!(in >> category >> x >> y >> seed >> birth) || category < 0 || category > 5 ||
                    x < 0 || x >= 32 || y < 0 || y >= 32 || seed > UINT32_MAX || birth < 0)
                    throw std::invalid_argument("Invalid queued follower");
                next.pending_.push_back({static_cast<objects::CATEGORIES>(category), x, y,
                                         static_cast<std::uint32_t>(seed), birth});
            }
        }
        in >> std::ws;
        if (!in.eof())
            throw std::invalid_argument("Trailing population data");
        for (auto row : history)
            if ((row[3] == 0 || row[3] == 2) && !waiting.count(row[0]))
                throw std::invalid_argument("Missing saved questioner");
        for (size_t i = 0; i < mates.size(); ++i)
            if (mates[i] >= 0) {
                size_t m = static_cast<size_t>(mates[i]);
                if (mates[m] != static_cast<int>(i) || next.people_[i]->questionID_ != -1 ||
                    next.people_[m]->questionID_ != -1)
                    throw std::invalid_argument("Invalid saved relationship");
                next.people_[i]->setSoulMatePtr(next.people_[m].get());
                if (i > m)
                    next.people_[i]->movementTarget_ = next.people_[m].get();
            }
        data_.setSelectedEntity(nullptr);
        objects_.people_ = std::move(next.people_);
        objects_.pending_ = std::move(next.pending_);
        objects_.spawnElapsed_ = 0;
        predictionHistory_ = std::move(history);
        historyLoaded_ = true;
        nextBirth_ = deadline;
        saveState();
    }
    bool GameWorldContext::reproduceIfDue() {
        if (!historyLoaded_ || firstQuestionOnly_ || !spawning_ || objects_.loveFactorDenom <= 0 ||
            objects_.percentSpawnCap <= 0)
            return false;
        const auto now = toolBox_.getLocalTime();
        if (now <= 0)
            return false;
        if (!nextBirth_) {
            nextBirth_ = now + 86400;
            return true;
        }
        if (now < nextBirth_)
            return false;
        // Original ObjectContainer tick resets its wall-clock deadline
        // to now+86400. No multiplied catch-up for missed days.
        nextBirth_ = now + 86400;
        objects_.spawnChildren(objects_.maxNumPeople(data_));
        saveState();
        return true;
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
                                         int rubies, const std::string& terrain) {
        if (states.size() > 64 || rubies < 0)
            throw std::invalid_argument("Invalid plant save");
        // Validate the entire saved sequence in an independent container.
        objects::ObjectContainer next;
        if (!terrain.empty() && !next.restoreTerrain(terrain))
            throw std::invalid_argument("Invalid saved terrain");
        for (const auto& p : states) {
            if (p.nextRuby < 0 || p.nextRuby > INT32_MAX)
                throw std::invalid_argument("Invalid ruby deadline");
            auto* plant = next.addPlant(
                "sprite_sheet_anim/Plants/plant" + std::to_string(p.type + 1) + ".xml", p.x, p.y,
                p.type, static_cast<int>(next.plants_.size()), false, data_, toolBox_, p.footprint);
            if (!plant)
                throw std::invalid_argument("Invalid saved plant placement");
            plant->setNextRubySpawn(static_cast<int>(p.nextRuby));
            if (p.rubyVisible)
                plant->ruby().enable(true);
            if (terrain.empty())
                next.expandWorld(true);
        }
        if (!terrain.empty() && !next.restoreTerrain(terrain))
            throw std::invalid_argument("Saved terrain overlaps a plant");
        objects_.paths_ = std::move(next.paths_);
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
            if (questionWaiting() >= 12 ||
                objects_.population() + static_cast<std::int64_t>(objects_.pendingCount()) >=
                    objects_.maxNumPeople(data_))
                break;
            auto* p = objects_.addQuestionPerson(qid, objects::QUESTION_WAITING);
            p->birthTime_ =
                static_cast<int>(std::min<std::int64_t>(INT32_MAX, toolBox_.getServerTime()));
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
