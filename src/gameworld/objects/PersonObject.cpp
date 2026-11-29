#include "game/gameworld/objects/PersonObject.h"
#include <stdexcept>
#include <limits>
#include <ctime>

namespace game::objects {
    void PersonObject::setRelationshipStatus(RELATIONSHIP_STATUS status) {
        relationshipStatus_ = status;
        field1dc_ = static_cast<int>(status);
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
    void PersonObject::setCategory(int category) { category_ = category; }
    void PersonObject::setDenomSize(int size) {
        if (size <= 0)
            throw std::invalid_argument("Invalid follower denomination");
        denomSize_ = size;
    }
    void PersonObject::Merge(int amount) {
        if (amount <= 0 || amount > std::numeric_limits<int>::max() - denomSize_)
            throw std::invalid_argument("Invalid merge amount");
        denomSize_ += amount;
        if (++mergeCount_ == 9) {
            mergeCount_ = 0;
            relationshipStatus_ = static_cast<RELATIONSHIP_STATUS>(0);
            setDenomSize(denomSize_);
            movementTarget_ = nullptr;
            birthTime_ = static_cast<int>(std::time(nullptr));
        }
    }
    void PersonObject::setQuestionMarkVisible(bool visible) { questionMark_ = visible; }
    void PersonObject::setExclamationMarkVisible(bool visible) { exclamationMark_ = visible; }
} // namespace game::objects
