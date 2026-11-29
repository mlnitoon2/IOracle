#pragma once
#include <vector>
#include <array>
#include <string>
#include <utility>
#include <functional>
#include "game/gameworld/objects/ObjectContainer.h"
#include "game/gameworld/tools/ToolBox.h"
#include "game/PersistentData.h"

namespace game {
    class GameWorldContext {
      public:
        void stopSpawning();
        void saveState();
        bool addTemporaryPlant(int type, int x, int y);
        void cancelPlant();
        bool acceptPlant(int price);
        void restorePlants(const std::vector<PersistentData::PlantState>& states, int rubies,
                           const std::string& terrain = {});
        void tickPlants(float delta);
        void tick(float delta);
        // Portable synchronization from HTTP catalog and local predictions.
        void syncQuestioners(const std::vector<std::pair<int, int>>& active);
        void readHighScore(const std::string& xml, std::vector<std::pair<std::string, int>>& scores,
                           int& position);
        // Portable reconstruction from existing prediction rows, not an original export.
        void restorePredictions(const std::vector<std::array<int, 4>>& rows,
                                bool animateNewRewards = false);
        // Portable save envelope until original binary serializer is recovered.
        std::string savePopulation() const;
        void loadPopulation(const std::string& snapshot);
        bool reproduceIfDue();
        // Portable callback supplied by the original Lua adapter when available.
        void setWagerRule(std::function<int(int, bool)> rule) { wagerRule_ = std::move(rule); }
        void setLiveWagerRule(std::function<int(std::uint64_t, int, bool)> rule) {
            liveWagerRule_ = std::move(rule);
        }
        std::int64_t nextBirth() const { return nextBirth_; }
        void checkForNewQuestions();
        bool outOfStuffToDo();
        PersistentData& persistentData() { return data_; }
        tools::ToolBox& toolBox() { return toolBox_; }
        void startSpawning();
        void startSpawning(bool firstOnly);
        objects::ObjectContainer& objects() { return objects_; }
        int questionWaiting();
        int exclamationWaiting();
        int getQuestionCost() const { return questionCost_; }
        void setQuestionCost(int cost);
        bool spawning() const { return spawning_; }
        // Portable adapter for the PersonObject state field at original offset 0x1d8.
        void setPersonStates(std::vector<int> states);

      private:
        int questionCost_ = 0;
        bool spawning_ = false;
        bool firstQuestionOnly_ = false;
        objects::ObjectContainer objects_;
        PersistentData data_;
        tools::ToolBox toolBox_;
        bool questionsAvailable_ = false;
        std::vector<std::pair<int, int>> activeQuestioners_;
        float questionSpawnElapsed_ = 0;
        bool historyLoaded_ = false;
        std::function<int(int, bool)> wagerRule_;
        std::function<int(std::uint64_t, int, bool)> liveWagerRule_;
        std::int64_t nextBirth_ = 0;
        std::vector<std::array<int, 4>> predictionHistory_;
    };
} // namespace game
