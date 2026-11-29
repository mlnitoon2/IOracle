#pragma once
#include <cstdint>
#include <functional>
#include <string_view>

namespace game {
    // Request scheduling is recovered from ARMv7; the transport is supplied by the host.
    class ServerPoller {
      public:
        enum class Resource { Questions, Answers, Settings, PlantInfo };
        using Clock = std::function<std::int64_t()>;
        using Request = std::function<void(Resource)>;
        ServerPoller(Clock clock, Request request);
        void setEnabled(bool enabled) { enabled_ = enabled; }
        void tick(float dt);
        void pollQuestions();
        void pollAnswers();
        void pollSettings();
        void pollPlantInfo();
        static std::string_view endpoint(Resource resource);

      private:
        Clock clock_;
        Request request_;
        std::int64_t nextQuestions_ = 0, nextSettings_ = 0, nextPlants_ = 0;
        bool enabled_ = false;
    };
} // namespace game
