#include "game/gameworld/objects/PersonObject.h"

namespace game::objects {
    void PersonObject::setRelationshipStatus(RELATIONSHIP_STATUS status) {
        relationshipStatus_ = status;
        relationshipDirty_ = false;
    }
    PersonObject* PersonObject::getSoulMatePtr() { return soulMate_; }
    void PersonObject::setSoulMatePtr(PersonObject* person) {
        soulMate_ = person;
        if (person)
            partnerName_ = person->name_;
        relationshipDirty_ = false;
    }
    void PersonObject::setMovementState(ENTITY_MOVEMENT_STATES state) { movementState_ = state; }
    void PersonObject::setFollowerState(FOLLOWER_STATES state) {
        followerState_ = state;
        touchEnabled_ = true;
    }
} // namespace game::objects
