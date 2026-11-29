#include "game/gameworld/objects/ObjectContainer.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>
#include <array>
#include <cstdlib>
#include <ctime>
#include <map>

namespace game::objects {
    ObjectContainer::ObjectContainer() {
        for (int x = 0; x < 5; ++x)
            for (int y = 0; y < 5; ++y)
                land_.emplace(x, y);
        recalculateEdges();
    }
    std::string ObjectContainer::saveTerrain() const {
        std::string result(1024, '0');
        for (auto [x, y] : land_)
            result[x * 32 + y] = paths_.count({x, y}) ? '2' : '1';
        return result;
    }
    bool ObjectContainer::restoreTerrain(const std::string& snapshot) {
        if (snapshot.size() != 1024 || snapshot[0] != '1')
            return false;
        std::set<std::pair<int, int>> land, paths;
        for (int i = 0; i < 1024; ++i) {
            if (snapshot[i] < '0' || snapshot[i] > '2')
                return false;
            if (snapshot[i] != '0')
                land.emplace(i / 32, i % 32);
            if (snapshot[i] == '2')
                paths.emplace(i / 32, i % 32);
        }
        if (land.size() < 2)
            return false;
        std::set<std::pair<int, int>> occupied{{0, 0}};
        for (const auto& plant : plants_) {
            auto p = plant->state();
            for (int dx = 0; dx < p.footprint; ++dx)
                for (int dy = 0; dy < p.footprint; ++dy) {
                    std::pair<int, int> cell{p.x + dx, p.y + dy};
                    if (!land.count(cell) || paths.count(cell))
                        return false;
                    occupied.insert(cell);
                }
        }
        if (occupied.size() >= land.size())
            return false;
        std::set<std::pair<int, int>> visited{{0, 0}};
        std::vector<std::pair<int, int>> todo{{0, 0}};
        for (size_t i = 0; i < todo.size(); ++i) {
            auto [x, y] = todo[i];
            for (auto [dx, dy] :
                 std::array<std::pair<int, int>, 4>{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}}) {
                std::pair<int, int> p{x + dx, y + dy};
                if (land.count(p) && visited.insert(p).second)
                    todo.push_back(p);
            }
        }
        if (visited.size() != land.size())
            return false;
        land_ = std::move(land);
        paths_ = std::move(paths);
        recalculateEdges();
        return true;
    }
    bool ObjectContainer::editTerrain(int mode, int x, int y) {
        if (mode < 1 || mode > 3 || x < 0 || y < 0 || x >= 32 || y >= 32 || (x == 0 && y == 0))
            return false;
        auto snapshot = saveTerrain();
        auto& tile = snapshot[x * 32 + y];
        if (mode != 1 && tile == '0')
            return false;
        tile = mode == 1 ? '1' : mode == 2 ? '0' : '2';
        return restoreTerrain(snapshot);
    }
    bool ObjectContainer::plantPlaceable(int x, int y, int footprint, bool legacy) const {
        if (footprint < 1 || footprint > 2 || x < 0 || y < 0 || x + footprint > 32 ||
            y + footprint > 32)
            return false;
        for (int dx = 0; dx < footprint; ++dx)
            for (int dy = 0; dy < footprint; ++dy) {
                std::pair<int, int> cell{x + dx, y + dy};
                if (!land_.count(cell) ||
                    (!legacy && (cell == std::pair<int, int>{0, 0} || paths_.count(cell))))
                    return false;
                for (const auto& plant : plants_) {
                    auto p = plant->state();
                    if (cell.first >= p.x && cell.first < p.x + p.footprint && cell.second >= p.y &&
                        cell.second < p.y + p.footprint)
                        return false;
                }
            }
        return true;
    }
    PlantObject* ObjectContainer::addPlant(const std::string& animation, int x, int y, int type,
                                           int id, bool temporary, PersistentData& data,
                                           tools::ToolBox& clock, int footprint) {
        if (temporary)
            footprint = 2;
        const bool legacy = !temporary && footprint == 1;
        if (type < 0 || type >= 12 || !plantPlaceable(x, y, footprint, legacy) ||
            plants_.size() >= 64)
            return nullptr;
        auto next =
            std::make_unique<PlantObject>(animation, x, y, type, id, data, clock, footprint);
        if (legacy)
            paths_.erase({x, y});
        next->setTempObject(temporary);
        auto* result = next.get();
        if (temporary)
            tempPlant_ = std::move(next);
        else
            plants_.push_back(std::move(next));
        return result;
    }
    void ObjectContainer::cancelTempObject() { tempPlant_.reset(); }
    bool ObjectContainer::acceptTempObject(int price, PersistentData& data) {
        if (!tempPlant_ || price < 0 || price > data.rubies() || plants_.size() >= 64)
            return false;
        const auto p = tempPlant_->state();
        if (!plantPlaceable(p.x, p.y, p.footprint) || data.getPlantStoreInfo(p.type).rt <= 0)
            return false;
        plants_.reserve(plants_.size() + 1);
        tempPlant_->setTempObject(false);
        plants_.push_back(std::move(tempPlant_));
        data.addRubies(-price);
        expandWorld();
        return true;
    }
    void ObjectContainer::recalculateEdges() {
        // Original inserts a type-3 empty cell once for each type-1 cardinal
        // neighbor (the original fine grid advances in steps of two).
        edges_.clear();
        std::set<std::pair<int, int>> candidates;
        for (auto [x, y] : land_)
            for (auto [dx, dy] :
                 std::array<std::pair<int, int>, 4>{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}}) {
                int nx = x + dx, ny = y + dy;
                if (nx >= 0 && ny >= 0 && nx < 32 && ny < 32 && !land_.count({nx, ny}))
                    candidates.emplace(nx, ny);
            }
        for (auto [x, y] : candidates)
            for (auto [dx, dy] :
                 std::array<std::pair<int, int>, 4>{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}})
                if (land_.count({x + dx, y + dy}))
                    edges_.emplace_back(x, y);
    }
    void ObjectContainer::expandWorld(bool legacy) {
        const size_t target = 25 + 12 * plants_.size();
        recalculateEdges();
        while (land_.size() < target && !edges_.empty()) {
            // The original randomEdge samples the weighted frontier. Keep
            // nearest-first only for migration of old plant-only saves.
            auto chosen = edges_[static_cast<size_t>(std::rand()) % edges_.size()];
            if (legacy) {
                chosen = *std::min_element(edges_.begin(), edges_.end(), [](auto a, auto b) {
                    auto dist = [](auto p) {
                        return (p.first - 2) * (p.first - 2) + (p.second - 2) * (p.second - 2);
                    };
                    return dist(a) < dist(b);
                });
            }
            land_.insert(chosen);
            recalculateEdges();
        }
    }

    void ObjectContainer::addPerson(PersonObject* person) {
        if (!person)
            throw std::invalid_argument("Null person");
        if (std::any_of(people_.begin(), people_.end(),
                        [&](const auto& p) { return p.get() == person; }))
            return;
        std::unique_ptr<PersonObject> owner(person);
        people_.push_back(std::move(owner));
    }
    PersonObject* ObjectContainer::addPerson(int x, int y) {
        auto person = std::make_unique<PersonObject>(x, y);
        auto* result = person.get();
        people_.push_back(std::move(person));
        return result;
    }
    PersonObject* ObjectContainer::addPerson() { return addPerson(0, 0); }
    void ObjectContainer::removePerson(PersonObject* person) {
        if (person && std::any_of(people_.begin(), people_.end(),
                                  [&](const auto& p) { return p.get() == person; }))
            person->markedForDelete_ = true;
    }
    PersonObject* ObjectContainer::findPersonByQID(int question) {
        // Original scans the vector in order, including deferred deletions.
        for (auto& person : people_)
            if (person->questionID_ == question)
                return person.get();
        return nullptr;
    }
    PersonObject* ObjectContainer::addQuestionPerson(int question, FOLLOWER_STATES state) {
        auto* person = addPerson();
        person->questionID_ = question;
        person->name_ = tools::ToolBox::getRandomName(std::uint32_t(question) * 2654435761u);
        person->setFollowerState(state);
        return person;
    }
    PersonObject* ObjectContainer::addFollower(CATEGORIES category, int denomination, int birthTime,
                                               std::string name, std::string partner,
                                               int relationship) {
        if (denomination <= 0)
            throw std::invalid_argument("Invalid denomination");
        auto* person = addPerson();
        person->setCategory(static_cast<int>(category));
        person->setDenomSize(denomination);
        person->birthTime_ = birthTime;
        person->name_ = name.empty() ? tools::ToolBox::getRandomName() : std::move(name);
        person->partnerName_ = std::move(partner);
        person->setRelationshipStatus(static_cast<RELATIONSHIP_STATUS>(relationship));
        return person;
    }
    void ObjectContainer::addPeople(int question, CATEGORIES category, int count) {
        if (count < 0 || count > 10000)
            throw std::invalid_argument("Invalid spawn count");
        auto* person = findPersonByQID(question);
        if (!person || person->markedForDelete_ || question < 0)
            return;
        // The original converts the questioner and queues count additional people.
        pending_.reserve(pending_.size() + static_cast<size_t>(count));
        person->questionID_ = -1;
        person->setCategory(static_cast<int>(category));
        person->setFollowerState(static_cast<FOLLOWER_STATES>(0));
        person->setQuestionMarkVisible(false);
        person->setExclamationMarkVisible(false);
        for (int i = 0; i < count; ++i)
            pending_.push_back({category, person->x_, person->y_,
                                std::uint32_t(question) * 2654435761u + std::uint32_t(i + 1),
                                person->birthTime_});
    }
    void ObjectContainer::removePeople(CATEGORIES category, int count) {
        // A wager may consume any of the unpaired followers currently gathering.
        // Abort the transient merge before applying denomination deductions.
        for (auto& p : people_)
            if (p->merging_ && p->category_ == static_cast<int>(category)) {
                p->merging_ = false;
                p->movementTarget_ = nullptr;
                p->path_.clear();
                p->wait_ = 0;
            }
        if (count < 0)
            throw std::invalid_argument("Invalid removal count");
        // Rewards queued by a previous result are already earned. Consume
        // them before splitting a larger denomination if no loose units remain.
        // Original searches 1000,100,10,1 in descending order, excluding
        // questioners, marked entities and nonzero relationship status.
        for (int denom : {1000, 100, 10, 1}) {
            for (auto& person : people_) {
                if (count < denom)
                    break;
                if (person->category_ == static_cast<int>(category) && !person->markedForDelete_ &&
                    person->questionID_ == -1 && person->denomSize_ == denom &&
                    person->field1dc_ == 0 && !person->movementTarget_ && !person->soulMate_) {
                    removePerson(person.get());
                    count -= denom;
                }
            }
        }
        for (size_t i = pending_.size(); count && i > 0;) {
            --i;
            if (pending_[i].category == category) {
                pending_.erase(pending_.begin() + static_cast<std::ptrdiff_t>(i));
                --count;
            }
        }
        // Original has a second denomination-breakup pass. Preserve the
        // represented remainder using smaller denominations; animation and
        // relationship-side effects are deferred to future reconstruction.
        for (int denom : {10, 100, 1000}) {
            if (!count || count >= denom)
                continue;
            auto it = std::find_if(people_.begin(), people_.end(), [&](const auto& p) {
                return p->category_ == static_cast<int>(category) && !p->markedForDelete_ &&
                       p->questionID_ == -1 && p->denomSize_ == denom && p->field1dc_ == 0 &&
                       !p->movementTarget_ && !p->soulMate_;
            });
            if (it == people_.end())
                continue;
            auto* person = it->get();
            int remainder = denom - count;
            const int birth = person->birthTime_;
            removePerson(person);
            for (int smaller : {100, 10, 1}) {
                if (smaller >= denom)
                    continue;
                while (remainder >= smaller) {
                    addFollower(category, smaller, birth, "", "", 0);
                    remainder -= smaller;
                }
            }
            break;
        }
    }
    void ObjectContainer::tick(float delta) {
        if (!std::isfinite(delta) || delta < 0)
            throw std::invalid_argument("Invalid world delta");
        spawnElapsed_ += delta;
        // Original checks >0.25, resets the timer and takes the last queued record.
        if (spawnElapsed_ > .25f) {
            spawnElapsed_ = 0;
            if (!pending_.empty()) {
                auto next = pending_.back();
                auto* child = addPerson(next.x, next.y);
                child->setCategory(static_cast<int>(next.category));
                child->name_ = tools::ToolBox::getRandomName(next.nameSeed);
                child->birthTime_ = next.birth;
                child->newbornAge_ = 0;
                pending_.pop_back();
            }
        }
        for (auto& person : people_)
            if (person->markedForDelete_)
                handleDivorce(person.get());
        for (auto& person : people_)
            if (person->movementTarget_ && person->movementTarget_->markedForDelete_) {
                person->movementTarget_ = nullptr;
                person->merging_ = false;
                person->path_.clear();
            }
        // Preserve original SuperVector swap-last removal.
        for (size_t i = 0; i < people_.size();) {
            if (people_[i]->markedForDelete_) {
                if (i + 1 != people_.size())
                    people_[i] = std::move(people_.back());
                people_.pop_back();
            } else
                ++i;
        }
        denomElapsed_ += delta;
        if (denomElapsed_ > 5.f) {
            denomElapsed_ = 0;
            HandleDenom();
        }
    }
    void ObjectContainer::handleCouple(PersonObject* first, PersonObject* second) {
        if (!first || !second || first == second || first->markedForDelete_ ||
            second->markedForDelete_)
            return;
        const bool newCouple = first->partnerName_.empty() && second->partnerName_.empty();
        if (newCouple)
            first->anniversary_ = second->anniversary_ =
                static_cast<std::int64_t>(std::time(nullptr));
        first->setSoulMatePtr(second);
        if (first->field1dc_ == 0)
            first->setRelationshipStatus(static_cast<RELATIONSHIP_STATUS>(1 + std::rand() % 4));
        else
            first->setRelationshipStatus(static_cast<RELATIONSHIP_STATUS>(first->field1dc_));
        first->setMovementState(static_cast<ENTITY_MOVEMENT_STATES>(3));
        second->setSoulMatePtr(first);
        second->setRelationshipStatus(first->getRelationshipStatus());
        second->movementTarget_ = first;
    }
    void ObjectContainer::handleDivorce(PersonObject* person) {
        if (!person || !person->soulMate_)
            return;
        auto* partner = person->soulMate_;
        if (std::any_of(people_.begin(), people_.end(),
                        [&](const auto& p) { return p.get() == partner; })) {
            partner->partnerName_.clear();
            partner->anniversary_ = 0;
            partner->setRelationshipStatus(static_cast<RELATIONSHIP_STATUS>(5));
            partner->setSoulMatePtr(nullptr);
            partner->movementTarget_ = nullptr;
        }
        person->partnerName_.clear();
        person->anniversary_ = 0;
        person->setRelationshipStatus(static_cast<RELATIONSHIP_STATUS>(5));
        person->setSoulMatePtr(nullptr);
        person->movementTarget_ = nullptr;
    }
    void ObjectContainer::findSoulMate(PersonObject* person) {
        if (!person || person->markedForDelete_ || person->questionID_ != -1 ||
            person->denomSize_ != 1 || person->field1dc_ != 0 || person->movementTarget_ ||
            person->soulMate_)
            return;
        for (auto& candidate : people_)
            if (candidate.get() != person && !candidate->markedForDelete_ &&
                candidate->category_ == person->category_ && candidate->denomSize_ == 1 &&
                candidate->field1dc_ == 0 && !candidate->movementTarget_ && !candidate->soulMate_ &&
                candidate->questionID_ == -1) {
                handleCouple(person, candidate.get());
                return;
            }
    }
    int ObjectContainer::maxNumPeople(PersistentData& data) const {
        std::int64_t cap = 100;
        auto& catalog = data;
        for (const auto& p : plants_)
            cap += std::max(0, catalog.getPlantStoreInfo(p->state().type).pop);
        return static_cast<int>(std::min<std::int64_t>(cap, 2147483647));
    }
    void ObjectContainer::moveFollowers(float delta) {
        if (!std::isfinite(delta) || delta < 0)
            return;
        std::set<std::pair<int, int>> occupied{{0, 0}};
        for (const auto& plant : plants_) {
            auto p = plant->state();
            for (int dx = 0; dx < p.footprint; ++dx)
                for (int dy = 0; dy < p.footprint; ++dy)
                    occupied.emplace(p.x + dx, p.y + dy);
        }
        // Avoid rebuilding A* obstacle data for every frame.
        const bool gridChanged =
            land_ != movementLand_ || occupied != movementOccupied_ || paths_ != movementPaths_;
        if (gridChanged) {
            movementLand_ = land_;
            movementPaths_ = paths_;
            movementOccupied_ = std::move(occupied);
            movementGrid_.setArea(static_cast<Pathfinder2D::TILE_TYPE>(3), 0, 0, 32, 32);
            walkable_.clear();
            for (auto [x, y] : land_)
                if (!movementOccupied_.count({x, y})) {
                    walkable_.emplace_back(x, y);
                    movementGrid_.setArea(
                        static_cast<Pathfinder2D::TILE_TYPE>(paths_.count({x, y}) ? 2 : 1), x, y, 1,
                        1);
                }
        }
        auto& grid = movementGrid_;
        auto& free = walkable_;
        if (free.empty())
            return;
        auto random = [](std::uint32_t& state) {
            state = state * 1664525u + 1013904223u;
            return state;
        };
        for (auto& p : people_) {
            if (p->markedForDelete_)
                continue;
            if (!p->wanderSeed_)
                p->wanderSeed_ = nextWanderSeed_++;
            auto& seed = p->wanderSeed_;
            // Explicit birth/arrival coordinates are already in world cells.
            // Only relocate if the requested cell is blocked (including the tree).
            if (!p->placed_ || !grid.movablePosition(p->x_, p->y_, false)) {
                if (!grid.movablePosition(p->x_, p->y_, false)) {
                    auto [x, y] = free[random(seed) % free.size()];
                    p->x_ = x;
                    p->y_ = y;
                }
                p->px_ = float(p->x_);
                p->py_ = float(p->y_);
                p->placed_ = true;
                p->path_.clear();
            }
            // A* produces valid paths; recheck only when world obstacles change.
            if (gridChanged && !std::all_of(p->path_.begin(), p->path_.end(), [&](auto v) {
                    return grid.movablePosition(int(v.x), int(v.y), false);
                })) {
                p->px_ = float(p->x_);
                p->py_ = float(p->y_);
                p->path_.clear();
            }
            if (p->storyPose_) {
                p->tick(delta);
                continue;
            }
            if (p->merging_) {
                auto* target = p->movementTarget_;
                if (target && target != p.get() && target->placed_ && !target->markedForDelete_ &&
                    p->path_.empty() && (p->x_ != target->x_ || p->y_ != target->y_))
                    grid.getPath(p->x_, p->y_, target->x_, target->y_, p->path_, false);
                p->tick(delta);
                continue;
            }
            if (p->followerState_ != QUESTION_WAITING && p->followerState_ != EXCLAMATION_WAITING &&
                p->path_.empty() && p->wait_ <= 0) {
                auto [x, y] = free[random(seed) % free.size()];
                // Partners approach the same nearby destination, rather than
                // following the previous shared route for the entire population.
                if (p->movementTarget_ && p->movementTarget_->placed_ &&
                    !p->movementTarget_->markedForDelete_) {
                    x = p->movementTarget_->x_;
                    y = p->movementTarget_->y_;
                }
                grid.getPath(p->x_, p->y_, x, y, p->path_, false);
                p->wait_ = 1.f + float(random(seed) % 300) / 100.f;
            }
            p->tick(delta);
        }
        // Commit a complete ten-person group atomically. Keeping the source
        // denominations intact while walking also makes mid-merge saves safe.
        for (auto& leader : people_) {
            if (!leader->merging_ || leader->movementTarget_ != leader.get() ||
                leader->markedForDelete_)
                continue;
            leader->mergeElapsed_ += delta;
            std::array<PersonObject*, 9> members{};
            size_t count = 0;
            bool arrived = leader->placed_;
            for (auto& member : people_) {
                if (member.get() == leader.get() || !member->merging_ ||
                    member->movementTarget_ != leader.get() || member->markedForDelete_)
                    continue;
                if (count < members.size())
                    members[count++] = member.get();
                arrived = arrived && member->placed_ && member->path_.empty() &&
                          std::hypot(member->px_ - leader->px_, member->py_ - leader->py_) < .01f;
            }
            if (count == members.size() && arrived) {
                const int denomination = leader->denomSize_;
                for (auto* member : members) {
                    leader->Merge(denomination);
                    member->merging_ = false;
                    member->movementTarget_ = nullptr;
                    removePerson(member);
                }
            } else if (count == members.size() && leader->mergeElapsed_ < 90.f)
                continue;
            // Incomplete or unreachable groups return to normal wandering.
            for (size_t i = 0; i < count; ++i) {
                members[i]->merging_ = false;
                members[i]->movementTarget_ = nullptr;
                members[i]->path_.clear();
                members[i]->wait_ = 0;
            }
            leader->merging_ = false;
            leader->movementTarget_ = nullptr;
            leader->wait_ = 0;
        }
        relationshipElapsed_ += delta;
        if (relationshipElapsed_ >= 8.f) {
            relationshipElapsed_ = 0;
            refreshRelationships();
        }
    }
    bool ObjectContainer::beginFollowerStory(std::uint64_t id) {
        endFollowerStory();
        for (auto& p : people_) {
            if (p->runtimeID_ != id || p->markedForDelete_ || p->questionID_ >= 0 || p->merging_)
                continue;
            auto hold = [](PersonObject& person) {
                person.storyPose_ = true;
                person.path_.clear();
                person.dx_ = person.dy_ = 0;
                person.animationAge_ = 0;
            };
            hold(*p);
            if (p->soulMate_ && !p->soulMate_->markedForDelete_ && !p->soulMate_->merging_)
                hold(*p->soulMate_);
            return true;
        }
        return false;
    }
    void ObjectContainer::endFollowerStory() {
        for (auto& p : people_)
            if (p->storyPose_) {
                p->storyPose_ = false;
                p->wait_ = 0;
                p->animationAge_ = 0;
            }
    }
    void ObjectContainer::refreshRelationships() {
        // The original pairing eligibility and vector order are retained.
        // Pair the first two eligible followers of each category in one scan.
        std::map<int, PersonObject*> waiting;
        for (auto& owner : people_) {
            auto* person = owner.get();
            if (person->markedForDelete_ || person->storyPose_ || person->questionID_ != -1 ||
                person->denomSize_ != 1 || person->field1dc_ != 0 || person->movementTarget_ ||
                person->soulMate_)
                continue;
            auto [it, inserted] = waiting.emplace(person->category_, person);
            if (!inserted) {
                handleCouple(it->second, person);
                waiting.erase(it);
            }
        }
    }
    void ObjectContainer::linkSoulMates() {
        // Reconnect saved names only when both records identify each other.
        for (auto& person : people_) {
            if (person->soulMate_ || person->partnerName_.empty() || person->markedForDelete_)
                continue;
            for (auto& other : people_)
                if (other.get() != person.get() && !other->soulMate_ && !other->markedForDelete_ &&
                    other->name_ == person->partnerName_ && other->partnerName_ == person->name_) {
                    handleCouple(person.get(), other.get());
                    break;
                }
        }
    }
    void ObjectContainer::HandleDenom() {
        // Binary scans categories 0..5 and tiers 1,10,100, taking ten eligible
        // people. Reserve a stationary target and let the other nine gather
        // along walkable paths before applying the nine Merge calls.
        for (int category = 0; category < 6; ++category)
            for (int denom : {1, 10, 100}) {
                std::array<PersonObject*, 10> group{};
                size_t count = 0;
                for (auto& p : people_) {
                    if (!p->markedForDelete_ && !p->storyPose_ && p->category_ == category &&
                        p->denomSize_ == denom && p->questionID_ == -1 && !p->movementTarget_ &&
                        !p->soulMate_ && p->field1dc_ == 0)
                        group[count++] = p.get();
                    if (count == group.size())
                        break;
                }
                if (count != group.size())
                    continue;
                for (auto* person : group) {
                    person->merging_ = true;
                    person->mergeElapsed_ = 0;
                    person->movementTarget_ = group[0];
                    person->path_.clear();
                    person->wait_ = 0;
                    person->dx_ = person->dy_ = 0;
                    // Snap the portable cell position to a valid path origin.
                    person->px_ = float(person->x_);
                    person->py_ = float(person->y_);
                }
            }
    }
    void ObjectContainer::halfSplit(PersonObject* person) {
        if (!person || person->markedForDelete_ || person->denomSize_ <= 1)
            return;
        const int denom = person->denomSize_;
        int smaller = 1;
        while (smaller <= denom / 100)
            smaller *= 10;
        if (denom % smaller)
            return;
        const int count = denom / smaller;
        if (count > 10000)
            return;
        // Original splits by powers of ten. Keep the portable total invariant.
        for (int i = 1; i < count; ++i)
            addFollower(static_cast<CATEGORIES>(person->category_), smaller, person->birthTime_, "",
                        "", 0);
        person->setDenomSize(smaller);
    }
    void ObjectContainer::spawnChildren() { spawnChildren(2147483647); }
    void ObjectContainer::spawnChildren(int capacity) {
        if (!std::isfinite(plantLove) || !std::isfinite(loveFactorDenom) ||
            !std::isfinite(percentSpawnCap) || plantLove <= 0 || loveFactorDenom <= 0 ||
            percentSpawnCap <= 0)
            return;
        // Original derives a capped multiplier from plant love, then
        // multiplies by person-vector count (not represented population).
        // Plant tuning and exact cap units remain unverified; caller supplies
        // already-normalized factors. No default invented tuning.
        double factor = std::min(double(plantLove) / loveFactorDenom, double(percentSpawnCap));
        int count = static_cast<int>(std::min(10000.0, factor * people_.size()));
        count = static_cast<int>(std::min<std::int64_t>(
            count, std::max<std::int64_t>(0, std::int64_t(capacity) - population() -
                                                 static_cast<std::int64_t>(pending_.size()))));
        for (int i = 0; i < count; ++i) {
            auto* child = addFollower(static_cast<CATEGORIES>(std::rand() % 6), 1,
                                      static_cast<int>(std::time(nullptr)), "", "", 0);
            child->newbornAge_ = 0;
        }
    }
    std::int64_t ObjectContainer::population() const {
        std::int64_t total = 0;
        for (const auto& p : people_)
            if (!p->markedForDelete_)
                total += p->denomSize_;
        return total;
    }
    std::int64_t ObjectContainer::population(CATEGORIES category) const {
        std::int64_t total = 0;
        for (const auto& p : people_)
            if (!p->markedForDelete_ && p->category_ == static_cast<int>(category))
                total += p->denomSize_;
        return total;
    }
} // namespace game::objects
