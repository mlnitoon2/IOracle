#pragma once
#include <string>
namespace game::objects {
    // Values 1 and 4 are confirmed by GameWorldContext's counting methods.
    enum FOLLOWER_STATES : int { QUESTION_WAITING = 1, EXCLAMATION_WAITING = 4 };
    enum RELATIONSHIP_STATUS : int {};
    enum ENTITY_MOVEMENT_STATES : int {};
    class PersonObject {
      public:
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
        FOLLOWER_STATES followerState_ = static_cast<FOLLOWER_STATES>(0);
        RELATIONSHIP_STATUS relationshipStatus_ = static_cast<RELATIONSHIP_STATUS>(0);
        ENTITY_MOVEMENT_STATES movementState_ = static_cast<ENTITY_MOVEMENT_STATES>(0);
        PersonObject* soulMate_ = nullptr;
        std::string name_, partnerName_;
        bool relationshipDirty_ = false, touchEnabled_ = false;
    };
} // namespace game::objects
