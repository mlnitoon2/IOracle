#include "game/EyeInSky/EyeInSky.h"
#include <algorithm>
#include <cmath>
namespace game {
    EyeInSky::EyeInSky(int width, int height, int depth) {
        setBound(width, height, depth);
        position_ = {width_ * .5f, height_ * .5f};
        target_ = position_;
    }
    void EyeInSky::setBound(int width, int height, int depth) {
        width_ = std::max(0, width);
        height_ = std::max(0, height);
        depth_ = std::max(0, depth);
        position_.x = std::clamp(position_.x, 0.f, float(width_));
        position_.y = std::clamp(position_.y, 0.f, float(height_));
    }
    void EyeInSky::centerCam(Vec2 point) {
        if (!std::isfinite(point.x) || !std::isfinite(point.y))
            return;
        target_ = {std::clamp(point.x, 0.f, float(width_)),
                   std::clamp(point.y, 0.f, float(height_))};
        centering_ = true;
    }
    void EyeInSky::zoomCamDeltaPerc(float factor) {
        if (!std::isfinite(factor) || factor <= 0)
            return;
        // Original rejects zoom factors outside .5..1; clamp the portable
        // gesture so an overshoot can still reach the limit.
        zoom_ = std::clamp(zoom_ * factor, .5f, 1.f);
    }
    void EyeInSky::moveCam(float x, float y, float z, bool bounded) {
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
            return;
        centering_ = false;
        position_.x += x / zoom_;
        position_.y += y / zoom_;
        z_ += z / zoom_;
        if (bounded) {
            position_.x = std::clamp(position_.x, 0.f, float(width_));
            position_.y = std::clamp(position_.y, 0.f, float(height_));
            z_ = std::clamp(z_, 0.f, float(depth_));
        }
    }
    void EyeInSky::tick(float delta) {
        if (!centering_ || !std::isfinite(delta) || delta <= 0)
            return;
        float factor = std::min(1.f, delta * 15.f);
        position_.x += (target_.x - position_.x) * factor;
        position_.y += (target_.y - position_.y) * factor;
        if (std::abs(target_.x - position_.x) + std::abs(target_.y - position_.y) < .01f) {
            position_ = target_;
            centering_ = false;
        }
    }
} // namespace game
