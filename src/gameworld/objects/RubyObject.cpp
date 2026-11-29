#include "game/gameworld/objects/RubyObject.h"
#include <cmath>
#include <stdexcept>
namespace game::objects {
    RubyObject::RubyObject(int x, int y, int plant, PersistentData& data)
        : data_(data), x_(x), y_(y), plant_(plant) {}
    void RubyObject::enable(bool value) {
        if (!value && enabled_)
            data_.addRubies(data_.getPlantStoreInfo(plant_).rr);
        enabled_ = value;
    }
    void RubyObject::tick(float seconds) {
        if (!std::isfinite(seconds) || seconds < 0)
            throw std::invalid_argument("Invalid ruby delta");
        if (!enabled_)
            return;
        elapsed_ = std::fmod(elapsed_ + seconds, 6.283185307179586 / 5.0);
        alpha_ = static_cast<std::uint8_t>((std::sin(elapsed_ * 5) + 1) * 127);
    }
    void RubyObject::setPos(int x, int y) {
        x_ = x;
        y_ = y;
    }
    void RubyObject::touchDown() {
        if (enabled_)
            enable(false);
    }
} // namespace game::objects
