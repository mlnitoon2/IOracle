#pragma once
#include "game/gameworld/objects/PersonObject.h"
#include <memory>
#include <vector>
#include <cstdint>
namespace game {
    class GameWorldContext;
}
namespace game::objects {
    // Original class and method names; portable storage rather than ARM ABI.
    class ObjectContainer {
        friend class game::GameWorldContext;

      public:
        ObjectContainer() = default;
        ~ObjectContainer() = default;
        ObjectContainer(const ObjectContainer&) = delete;
        ObjectContainer& operator=(const ObjectContainer&) = delete;
        void addPerson(PersonObject* person);
        PersonObject* addPerson(int x, int y);
        PersonObject* addPerson();
        void removePerson(PersonObject* person);
        PersonObject* findPersonByQID(int question);
        PersonObject* addQuestionPerson(int question, FOLLOWER_STATES state);
        PersonObject* addFollower(CATEGORIES category, int denomination, int birthTime,
                                  std::string name, std::string partner, int relationship);
        void addPeople(int question, CATEGORIES category, int count);
        void removePeople(CATEGORIES category, int count);
        void tick(float delta);
        void HandleDenom();
        void halfSplit(PersonObject* person);
        void handleCouple(PersonObject* first, PersonObject* second);
        void handleDivorce(PersonObject* person);
        void findSoulMate(PersonObject* person);
        void refreshRelationships();
        void linkSoulMates();
        // Original spawnChildren depends on plant-derived love and server settings.
        // Portable context inputs; no reproduction until configured.
        void spawnChildren();
        float plantLove = 0, loveFactorDenom = 0, percentSpawnCap = 0;
        // Portable inspection adapters: represented population, not sprite count.
        std::int64_t population() const;
        std::int64_t population(CATEGORIES category) const;
        const auto& people() const { return people_; }

      private:
        struct NewPPLStruct {
            CATEGORIES category;
            int x, y;
        };
        std::vector<std::unique_ptr<PersonObject>> people_;
        std::vector<NewPPLStruct> pending_;
        float spawnElapsed_ = 0, denomElapsed_ = 0;
    };
} // namespace game::objects
