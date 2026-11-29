#pragma once
#include <cstdint>
#include <functional>
#include <string>

namespace game::tools {
    class ToolBox {
      public:
        using Clock = std::function<std::int64_t()>;
        ToolBox();
        explicit ToolBox(Clock clock);
        void setCameraTopLeft(float x, float y);
        static std::string getRandomName();
        // Stable identity adapter for prediction-history replay.
        static std::string getRandomName(std::uint32_t seed);
        void calibrateTime(int serverTime);
        std::int64_t getLocalTime();
        std::int64_t getServerTime();
        void setStoryLock(bool locked);
        bool storyLocked() const { return storyLocked_; }
        void setStoryLockListener(std::function<void()> callback);

      private:
        Clock clock_;
        std::int64_t localAtCalibration_ = 0, serverAtCalibration_ = 0;
        float cameraX_ = 0, cameraY_ = 0;
        bool storyLocked_ = false;
        std::function<void()> storyLockListener_;
    };
} // namespace game::tools
