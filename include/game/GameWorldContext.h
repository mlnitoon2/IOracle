#pragma once
#include <vector>
#include "game/gameworld/objects/PersonObject.h"
#include "game/gameworld/tools/ToolBox.h"
#include "game/PersistentData.h"

namespace game {
    class GameWorldContext {
      public:
        void stopSpawning();
        void checkForNewQuestions();
        bool outOfStuffToDo();
        PersistentData& persistentData() { return data_; }
        tools::ToolBox& toolBox() { return toolBox_; }
        void startSpawning();
        int questionWaiting();
        int exclamationWaiting();
        bool spawning() const { return spawning_; }
        // Portable adapter for the PersonObject state field at original offset 0x1d8.
        void setPersonStates(std::vector<int> states);

      private:
        bool spawning_ = false;
        std::vector<objects::PersonObject> people_;
        PersistentData data_;
        tools::ToolBox toolBox_;
        bool questionsAvailable_ = false;
    };
} // namespace game
