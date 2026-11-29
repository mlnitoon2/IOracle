#pragma once
#include "game/PersistentData.h"
#include <cstdint>
namespace game::objects {
    class RubyObject {
      public:
        RubyObject(int x, int y, int plant, PersistentData& data);
        void enable(bool value);
        void tick(float seconds);
        void setPos(int x, int y);
        void touchDown();
        bool enabled() const { return enabled_; }
        std::uint8_t alpha() const { return alpha_; }

      private:
        PersistentData& data_;
        int x_, y_, plant_;
        bool enabled_ = false;
        double elapsed_ = 0;
        std::uint8_t alpha_ = 127;
    };
} // namespace game::objects
