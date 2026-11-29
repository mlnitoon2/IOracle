#pragma once
#include "game/gameworld/objects/RubyObject.h"
#include "game/gameworld/tools/ToolBox.h"
#include <array>
#include <string>
#include <cstdint>
namespace game::objects {
    class PlantObject {
      public:
        PlantObject(const std::string& animation, int x, int y, int type, int id,
                    PersistentData& data, tools::ToolBox& clock, int footprint = 1);
        void setColor(unsigned char r, unsigned char g, unsigned char b, unsigned char a);
        void setTempColor(unsigned char r, unsigned char g, unsigned char b, unsigned char a);
        void setZoom(float zoom);
        void setNextRubySpawn(int timestamp);
        void setTempObject(bool temp);
        void setPos(int x, int y);
        void setToLevel(int level);
        void touchDown();
        void touchCancel();
        void touchUp();
        void tick(float seconds);
        PersistentData::PlantState state() const;
        RubyObject& ruby() { return ruby_; }
        std::int64_t nextRubySpawn() const { return nextRubySpawn_; }
        bool dragging() const { return dragging_; }

      private:
        PersistentData& data_;
        tools::ToolBox& clock_;
        std::string animation_;
        int x_, y_, type_, id_, frame_ = 0, footprint_ = 1;
        RubyObject ruby_;
        std::int64_t nextRubySpawn_ = 0;
        float zoom_ = 1, hold_ = 0;
        bool temp_ = false, pressed_ = false, dragging_ = false;
        std::array<unsigned char, 4> color_ = {255, 255, 255, 255},
                                     tempColor_ = {255, 255, 255, 255};
    };
} // namespace game::objects
