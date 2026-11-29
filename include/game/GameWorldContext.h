#pragma once
#include <vector>
#include <array>
#include "game/gameworld/objects/ObjectContainer.h"
#include "game/gameworld/tools/ToolBox.h"
#include "game/PersistentData.h"

namespace game {
    class GameWorldContext {
      public:
        void stopSpawning();
        void saveState();
        // Portable reconstruction from existing prediction rows, not an original export.
        void restorePredictions(const std::vector<std::array<int, 4>>& rows);
        void checkForNewQuestions();
        bool outOfStuffToDo();
        PersistentData& persistentData() { return data_; }
        tools::ToolBox& toolBox() { return toolBox_; }
        void startSpawning();
        objects::ObjectContainer& objects() { return objects_; }
        int questionWaiting();
        int exclamationWaiting();
        bool spawning() const { return spawning_; }
        // Portable adapter for the PersonObject state field at original offset 0x1d8.
        void setPersonStates(std::vector<int> states);

      private:
        bool spawning_ = false;
        objects::ObjectContainer objects_;
        PersistentData data_;
        tools::ToolBox toolBox_;
        bool questionsAvailable_ = false;
    };
} // namespace game
