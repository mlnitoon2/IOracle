#include "game/gameworld/tools/ToolBox.h"
#include <ctime>
#include <stdexcept>
#include <utility>

namespace game::tools {
    ToolBox::ToolBox() : ToolBox([] { return static_cast<std::int64_t>(std::time(nullptr)); }) {}
    ToolBox::ToolBox(Clock clock) : clock_(std::move(clock)) {
        if (!clock_)
            throw std::invalid_argument("Missing clock");
    }
    void ToolBox::setCameraTopLeft(float x, float y) {
        cameraX_ = x;
        cameraY_ = y;
    }
    void ToolBox::calibrateTime(int serverTime) {
        localAtCalibration_ = getLocalTime();
        serverAtCalibration_ = serverTime;
    }
    std::int64_t ToolBox::getLocalTime() { return clock_(); }
    std::int64_t ToolBox::getServerTime() {
        return getLocalTime() - localAtCalibration_ + serverAtCalibration_;
    }
    void ToolBox::setStoryLock(bool locked) {
        storyLocked_ = locked;
        if (storyLockListener_)
            storyLockListener_();
    }
    void ToolBox::setStoryLockListener(std::function<void()> callback) {
        storyLockListener_ = std::move(callback);
    }
} // namespace game::tools
