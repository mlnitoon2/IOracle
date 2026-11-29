#include "game/gameworld/objects/PersonObject.h"
#include <stdexcept>
#include <limits>
#include <ctime>
#include <algorithm>
#include <cmath>
#include <atomic>

namespace game::objects {
    std::uint64_t PersonObject::nextRuntimeID() {
        static std::atomic<std::uint64_t> next{1};
        return next.fetch_add(1, std::memory_order_relaxed);
    }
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
        if (followerState_ != state) {
            animationAge_ = 0;
            path_.clear();
            dx_ = dy_ = 0;
        }
        followerState_ = state;
        touchEnabled_ = true;
    }
    void PersonObject::setCategory(int category) {
        category_ = category;
        // Exact ARMv7 switch table in setCategory.
        static constexpr std::array<std::array<unsigned char, 3>, 6> colors{{{117, 140, 255},
                                                                             {74, 240, 121},
                                                                             {228, 87, 249},
                                                                             {255, 227, 95},
                                                                             {244, 92, 105},
                                                                             {255, 173, 185}}};
        color_ = category >= 0 && category < 6 ? colors[category]
                                               : std::array<unsigned char, 3>{255, 255, 255};
    }
    PersonObject::Visual PersonObject::visual() const {
        return {px_,
                py_,
                dx_,
                dy_,
                category_,
                denomSize_,
                questionID_,
                int(followerState_),
                soulMate_ != nullptr,
                color_,
                name_,
                partnerName_,
                birthTime_,
                int(relationshipStatus_),
                anniversary_,
                newbornAge_,
                animationAge_,
                facing_,
                runtimeID_,
                storyPose_};
    }
    void PersonObject::getMove() {
        dx_ = dy_ = 0;
        if (!path_.empty()) {
            dx_ = path_.front().x - px_;
            dy_ = path_.front().y - py_;
        }
    }
    void PersonObject::updateAnimation(float delta) {
        // Direction is retained while idle; changing states restarts the
        // original sprite sequence instead of sampling a shared world clock.
        int state = 0;
        if (followerState_ == QUESTION_WAITING)
            state = 1;
        else if (followerState_ == EXCLAMATION_WAITING)
            state = 4;
        else if (std::abs(dx_) > .001f || std::abs(dy_) > .001f) {
            facing_ = std::abs(dx_) >= std::abs(dy_) ? (dx_ > 0 ? 1 : 2) : (dy_ > 0 ? 3 : 4);
            state = 4 + facing_;
        }
        if (state != animationState_) {
            animationState_ = state;
            animationAge_ = 0;
        } else
            animationAge_ = std::fmod(animationAge_ + delta, 1024.f);
    }
    void PersonObject::tick(float delta) {
        if (!std::isfinite(delta) || delta <= 0 || !placed_)
            return;
        if (newbornAge_ >= 0)
            newbornAge_ = std::min(60.f, newbornAge_ + delta);
        wait_ = std::max(0.f, wait_ - delta);
        if (storyPose_ || followerState_ == QUESTION_WAITING ||
            followerState_ == EXCLAMATION_WAITING) {
            dx_ = dy_ = 0;
            updateAnimation(delta);
            return;
        }
        float remaining = std::min(delta, .25f) * .85f;
        while (remaining > 0 && !path_.empty()) {
            getMove();
            float distance = std::hypot(dx_, dy_);
            if (distance <= remaining || distance < .0001f) {
                px_ = path_.front().x;
                py_ = path_.front().y;
                path_.pop_front();
                x_ = int(std::lround(px_));
                y_ = int(std::lround(py_));
                remaining = std::max(0.f, remaining - distance);
            } else {
                px_ += dx_ / distance * remaining;
                py_ += dy_ / distance * remaining;
                remaining = 0;
            }
        }
        if (path_.empty())
            dx_ = dy_ = 0;
        else
            getMove();
        updateAnimation(delta);
    }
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
            setRelationshipStatus(static_cast<RELATIONSHIP_STATUS>(0));
            animationAge_ = 0;
            setDenomSize(denomSize_);
            movementTarget_ = nullptr;
            birthTime_ = static_cast<int>(std::time(nullptr));
        }
    }
    void PersonObject::setQuestionMarkVisible(bool visible) { questionMark_ = visible; }
    void PersonObject::setExclamationMarkVisible(bool visible) { exclamationMark_ = visible; }
} // namespace game::objects
