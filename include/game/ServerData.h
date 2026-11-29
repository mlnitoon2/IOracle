#pragma once
#include <map>
#include <vector>
#include <string>

namespace game {
    struct PlantInfo {
        int i = 0, pop = 0, rr = 0, rt = 0;
        float l = 0, d = 0;
    };
    struct Reward {
        int amount = 0;
        std::string message;
    };
    struct AnswerCount {
        int answerID = 0, count = 0;
    };
    std::map<std::string, float> parseSettings(const std::string& xml);
    std::vector<PlantInfo> parsePlantInfo(const std::string& xml);
    std::vector<Reward> parseRewards(const std::string& xml);
    std::map<int, int> parseSurvey(const std::string& xml);
    std::vector<AnswerCount> parseLifeline(const std::string& xml);
} // namespace game
