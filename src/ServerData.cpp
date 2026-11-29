#include "game/ServerData.h"
#include "game/GameWorldContext.h"
#include <limits>
#include "sys/res/Resources.h"
#include <cmath>
#include <stdexcept>

namespace game {
    namespace {
        using sys::res::XmlNode;
        XmlNode root(const std::string& xml, const char* expected) {
            auto n = sys::res::parseXML(xml);
            if (n.name != expected)
                throw std::runtime_error("Unexpected server XML root");
            return n;
        }
        int integer(const XmlNode& n, const char* key) {
            size_t end = 0;
            auto s = n.attr(key, "0");
            int v = std::stoi(s, &end);
            if (end != s.size())
                throw std::runtime_error("Invalid integer");
            return v;
        }
        float real(const XmlNode& n, const char* key) {
            size_t end = 0;
            auto s = n.attr(key, "0");
            float v = std::stof(s, &end);
            if (end != s.size() || !std::isfinite(v))
                throw std::runtime_error("Invalid float");
            return v;
        }
    } // namespace
    std::map<std::string, float> parseSettings(const std::string& xml) {
        auto n = root(xml, "s");
        std::map<std::string, float> result;
        for (const auto& child : n.children)
            if (child.name == "d") {
                auto key = child.attr("d");
                if (key == "ShowAds" || key == "QuestionCost" || key == "PercentSpawnCap" ||
                    key == "LoveFactorDenom")
                    result[key] = real(child, "v");
            }
        return result;
    }
    std::vector<PlantInfo> parsePlantInfo(const std::string& xml) {
        auto n = root(xml, "ps");
        std::vector<PlantInfo> result;
        for (const auto& c : n.children)
            if (c.name == "p")
                result.push_back({integer(c, "i"), integer(c, "pop"), integer(c, "rr"),
                                  integer(c, "rt"), real(c, "l"), real(c, "d")});
        return result;
    }
    std::vector<Reward> parseRewards(const std::string& xml) {
        auto n = root(xml, "rewards");
        std::vector<Reward> result;
        for (const auto& c : n.children)
            if (c.name == "reward")
                result.push_back({integer(c, "amount"), c.attr("message")});
        return result;
    }
    std::map<int, int> parseSurvey(const std::string& xml) {
        auto n = root(xml, "survey");
        std::map<int, int> result;
        for (const auto& c : n.children)
            if (c.name == "answer")
                ++result[integer(c, "answerID")];
        return result;
    }
    std::vector<AnswerCount> parseLifeline(const std::string& xml) {
        auto n = root(xml, "lifeline");
        std::vector<AnswerCount> result;
        for (const auto& c : n.children)
            if (c.name == "answer")
                result.push_back({integer(c, "answerID"), integer(c, "count")});
        return result;
    }
    void GameWorldContext::readHighScore(const std::string& xml,
                                         std::vector<std::pair<std::string, int>>& scores,
                                         int& position) {
        auto n = root(xml, "highscores");
        std::vector<std::pair<std::string, int>> next;
        int rank = 0;
        for (const auto& c : n.children) {
            if (c.name == "highscore") {
                int count = integer(c, "count");
                if (count < 0 || next.size() >= 10)
                    throw std::runtime_error("Invalid highscore entry");
                next.emplace_back(c.attr("user"), count);
            } else if (c.name == "user") {
                int value = integer(c, "position");
                if (value < 0 || value == std::numeric_limits<int>::max())
                    throw std::runtime_error("Invalid highscore position");
                rank = value + 1;
            }
        }
        scores = std::move(next);
        position = rank;
    }
} // namespace game
