#include "game/gameworld/objects/PlantObject.h"
#include <cmath>
#include <stdexcept>
namespace game::objects {
    PlantObject::PlantObject(const std::string& animation, int x, int y, int type, int id,
                             PersistentData& data, tools::ToolBox& clock, int footprint)
        : data_(data), clock_(clock), animation_(animation), x_(x), y_(y), type_(type), id_(id),
          footprint_(footprint), ruby_(x, y, type, data) {
        if (footprint != 1 && footprint != 2)
            throw std::invalid_argument("Invalid plant footprint");
        nextRubySpawn_ = clock_.getLocalTime() + data_.getPlantStoreInfo(type_).rt;
    }
    void PlantObject::setColor(unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
        color_ = {r, g, b, a};
    }
    void PlantObject::setTempColor(unsigned char r, unsigned char g, unsigned char b,
                                   unsigned char a) {
        tempColor_ = {r, g, b, a};
    }
    void PlantObject::setZoom(float zoom) {
        if (!std::isfinite(zoom) || zoom <= 0)
            throw std::invalid_argument("Invalid plant zoom");
        zoom_ = zoom;
    }
    void PlantObject::setNextRubySpawn(int timestamp) {
        auto now = clock_.getLocalTime();
        nextRubySpawn_ = timestamp < now ? now + 5 : timestamp;
    }
    void PlantObject::setTempObject(bool temp) { temp_ = temp; }
    void PlantObject::setPos(int x, int y) {
        x_ = x;
        y_ = y;
        ruby_.setPos(x, y);
    }
    void PlantObject::setToLevel(int) { frame_ = 0; }
    void PlantObject::touchDown() {
        if (temp_) {
            pressed_ = true;
            hold_ = 0;
        }
    }
    void PlantObject::touchCancel() {
        pressed_ = false;
        dragging_ = false;
    }
    void PlantObject::touchUp() {
        pressed_ = false;
        dragging_ = false;
    }
    void PlantObject::tick(float seconds) {
        if (!std::isfinite(seconds) || seconds < 0)
            throw std::invalid_argument("Invalid plant delta");
        if (pressed_) {
            hold_ += seconds;
            if (hold_ > .5f) {
                dragging_ = true;
                pressed_ = false;
            }
        }
        if (temp_)
            return;
        ruby_.tick(seconds);
        auto now = clock_.getLocalTime();
        auto info = data_.getPlantStoreInfo(type_);
        if (info.rt <= 0)
            return;
        if (ruby_.enabled())
            nextRubySpawn_ = now + info.rt;
        else if (now > nextRubySpawn_)
            ruby_.enable(true);
    }
    PersistentData::PlantState PlantObject::state() const {
        return {type_, x_, y_, nextRubySpawn_, ruby_.enabled(), ruby_.alpha(), footprint_};
    }
} // namespace game::objects
