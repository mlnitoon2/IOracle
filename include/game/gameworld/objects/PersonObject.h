#pragma once
#include <string>
#include <array>
#include <cstdint>
#include <list>
#include "game/gameworld/tools/pathworld.h"
namespace game {
    class GameWorldContext;
}
namespace game::objects {
    // Values 1 and 4 are confirmed by GameWorldContext's counting methods.
    enum FOLLOWER_STATES : int { QUESTION_WAITING = 1, EXCLAMATION_WAITING = 4 };
    enum CATEGORIES : int {};
    enum RELATIONSHIP_STATUS : int {};
    enum ENTITY_MOVEMENT_STATES : int {};
    class PersonObject {
        friend class ObjectContainer;
        friend class game::GameWorldContext;

      public:
        PersonObject() = default;
        PersonObject(int x, int y) : x_(x), y_(y) {}
        void setCategory(int category);
        void getMove();
        void tick(float delta);
        // Portable read-only renderer data.
        struct Visual {
            float x = 0, y = 0, dx = 0, dy = 0;
            int category = 0, denomination = 1, question = -1, state = 0;
            bool coupled = false;
            std::array<unsigned char, 3> color{255, 255, 255};
            std::string name, partner;
            int birth = 0, relationship = 0;
            std::int64_t anniversary = 0;
            float newbornAge = -1;
            float animationAge = -1;
            int facing = 0;
            std::uint64_t runtimeID = 0;
            bool storyPose = false;
            // Renderer-only original questioner pose, populated by the Lua bridge.
            int luaQuestionPose = 0;
        };
        Visual visual() const;
        bool deleted() const { return markedForDelete_; }
        void setDenomSize(int size);
        void Merge(int amount);
        void setQuestionMarkVisible(bool visible);
        int getQuestionID() const { return questionID_; }
        void setExclamationMarkVisible(bool visible);
        void setRelationshipStatus(RELATIONSHIP_STATUS status);
        RELATIONSHIP_STATUS getRelationshipStatus() const { return relationshipStatus_; }
        PersonObject* getSoulMatePtr();
        void setSoulMatePtr(PersonObject* person);
        void setMovementState(ENTITY_MOVEMENT_STATES state);
        void setFollowerState(FOLLOWER_STATES state);
        FOLLOWER_STATES getFollowerState() const { return followerState_; }
        void setName(const std::string& name) { name_ = name; }
        const std::string& partnerName() const { return partnerName_; }
        bool touchEnabled() const { return touchEnabled_; }

      private:
        static std::uint64_t nextRuntimeID();
        std::uint64_t runtimeID_ = nextRuntimeID();
        FOLLOWER_STATES followerState_ = static_cast<FOLLOWER_STATES>(0);
        RELATIONSHIP_STATUS relationshipStatus_ = static_cast<RELATIONSHIP_STATUS>(0);
        ENTITY_MOVEMENT_STATES movementState_ = static_cast<ENTITY_MOVEMENT_STATES>(0);
        PersonObject* soulMate_ = nullptr;
        PersonObject* movementTarget_ = nullptr;
        std::string name_, partnerName_;
        int x_ = 0, y_ = 0, questionID_ = -1, category_ = 0, denomSize_ = 1, mergeCount_ = 0,
            birthTime_ = 0, field1dc_ = 0;
        std::int64_t anniversary_ = 0;
        float newbornAge_ = -1;
        // Portable animation state, separate from unrecovered original enum values.
        float animationAge_ = 0;
        int animationState_ = 0, facing_ = 0;
        void updateAnimation(float delta);
        bool markedForDelete_ = false, questionMark_ = false, exclamationMark_ = false;
        std::array<unsigned char, 3> color_{117, 140, 255};
        std::list<Pathfinder2D::Pos> path_;
        float px_ = 0, py_ = 0, dx_ = 0, dy_ = 0, wait_ = 0;
        std::uint32_t wanderSeed_ = 0;
        bool placed_ = false;
        // Transient denomination gathering; saves keep the original individuals until commit.
        bool merging_ = false;
        float mergeElapsed_ = 0;
        bool relationshipDirty_ = false, touchEnabled_ = false;
        bool storyPose_ = false;
    };
} // namespace game::objects
