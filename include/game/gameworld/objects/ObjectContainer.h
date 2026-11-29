#pragma once
#include "game/gameworld/objects/PersonObject.h"
#include "game/gameworld/objects/PlantObject.h"
#include <set>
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
        ObjectContainer();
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
        PlantObject* addPlant(const std::string& animation, int x, int y, int type, int id,
                              bool temporary, PersistentData& data, tools::ToolBox& clock,
                              int footprint = 1);
        bool acceptTempObject(int price, PersistentData& data);
        void cancelTempObject();
        void expandWorld(bool legacy = false);
        void recalculateEdges();
        const auto& edges() const { return edges_; }
        const auto& land() const { return land_; }
        const auto& paths() const { return paths_; }
        bool editTerrain(int mode, int x, int y);
        std::string saveTerrain() const;
        bool restoreTerrain(const std::string& snapshot);
        const auto& plants() const { return plants_; }
        bool plantPlaceable(int x, int y, int footprint = 2, bool legacy = false) const;
        void halfSplit(PersonObject* person);
        void handleCouple(PersonObject* first, PersonObject* second);
        void handleDivorce(PersonObject* person);
        void findSoulMate(PersonObject* person);
        void refreshRelationships();
        // Portable world/path integration, not original exported ABI.
        void moveFollowers(float delta);
        bool beginFollowerStory(std::uint64_t id);
        void endFollowerStory();
        int maxNumPeople(PersistentData& data) const;
        void linkSoulMates();
        // Original spawnChildren depends on plant-derived love and server settings.
        // Portable context inputs; no reproduction until configured.
        void spawnChildren();
        void spawnChildren(int capacity);
        float plantLove = 0, loveFactorDenom = 0, percentSpawnCap = 0;
        // Portable inspection adapters: represented population, not sprite count.
        std::int64_t population() const;
        std::int64_t population(CATEGORIES category) const;
        const auto& people() const { return people_; }
        size_t pendingCount() const { return pending_.size(); }

      private:
        struct NewPPLStruct {
            CATEGORIES category;
            int x, y;
            std::uint32_t nameSeed = 0;
            int birth = 0;
        };
        std::vector<std::unique_ptr<PersonObject>> people_;
        std::vector<std::unique_ptr<PlantObject>> plants_;
        std::unique_ptr<PlantObject> tempPlant_;
        std::set<std::pair<int, int>> land_;
        std::set<std::pair<int, int>> paths_{{0, 1}, {0, 2}, {1, 0}, {1, 1}, {2, 0}};
        std::vector<std::pair<int, int>> edges_;
        std::vector<NewPPLStruct> pending_;
        Pathfinder2D::PathWorld movementGrid_{32, 32};
        std::vector<std::pair<int, int>> walkable_;
        std::set<std::pair<int, int>> movementLand_, movementOccupied_, movementPaths_;
        std::uint32_t nextWanderSeed_ = 1;
        float relationshipElapsed_ = 0;
        float spawnElapsed_ = 0, denomElapsed_ = 0;
    };
} // namespace game::objects
