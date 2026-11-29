#include "game/ServerPoller.h"
#include <stdexcept>
#include <utility>

namespace game {
    ServerPoller::ServerPoller(Clock clock, Request request)
        : clock_(std::move(clock)), request_(std::move(request)) {
        if (!clock_ || !request_)
            throw std::invalid_argument("Missing polling adapter");
    }
    void ServerPoller::tick(float) {
        if (!enabled_)
            return;
        const auto now = clock_();
        if (now >= nextQuestions_) {
            nextQuestions_ = now + 21600;
            pollQuestions();
            pollAnswers();
        }
        if (now >= nextSettings_) {
            nextSettings_ = now + 600;
            pollSettings();
        }
        if (now >= nextPlants_) {
            nextPlants_ = now + 21600;
            pollPlantInfo();
        }
    }
    void ServerPoller::pollQuestions() { request_(Resource::Questions); }
    void ServerPoller::pollAnswers() { request_(Resource::Answers); }
    void ServerPoller::pollSettings() { request_(Resource::Settings); }
    void ServerPoller::pollPlantInfo() { request_(Resource::PlantInfo); }
    std::string_view ServerPoller::endpoint(Resource resource) {
        switch (resource) {
        case Resource::Questions:
            return "activequestions.php";
        case Resource::Answers:
            return "answers.php";
        case Resource::Settings:
            return "settings.php";
        case Resource::PlantInfo:
            return "plantinfo.php";
        }
        throw std::invalid_argument("Unknown poll resource");
    }
} // namespace game
