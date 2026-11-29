#include "game/gameworld/objects/ObjectContainer.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace game::objects {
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
        person->name_ = std::move(name);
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
            pending_.push_back({category, person->x_, person->y_});
    }
    void ObjectContainer::removePeople(CATEGORIES category, int count) {
        if (count < 0)
            throw std::invalid_argument("Invalid removal count");
        // Original searches 1000,100,10,1 in descending order, excluding
        // questioners, marked entities and nonzero relationship status.
        for (int denom : {1000, 100, 10, 1}) {
            for (auto& person : people_) {
                if (count < denom)
                    break;
                if (person->category_ == static_cast<int>(category) && !person->markedForDelete_ &&
                    person->questionID_ == -1 && person->denomSize_ == denom &&
                    static_cast<int>(person->relationshipStatus_) == 0) {
                    removePerson(person.get());
                    count -= denom;
                }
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
                       p->questionID_ == -1 && p->denomSize_ == denom &&
                       static_cast<int>(p->relationshipStatus_) == 0;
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
                addPerson(next.x, next.y)->setCategory(static_cast<int>(next.category));
                pending_.pop_back();
            }
        }
        for (auto& person : people_) {
            if (!person->markedForDelete_)
                continue;
            for (auto& other : people_) {
                if (other->soulMate_ == person.get()) {
                    other->setSoulMatePtr(nullptr);
                    other->setRelationshipStatus(static_cast<RELATIONSHIP_STATUS>(0));
                }
            }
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
