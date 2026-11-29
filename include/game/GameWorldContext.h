#pragma once
#include <vector>

namespace game {
    class GameWorldContext {
    public:
        void stopSpawning();
        void startSpawning();
        int questionWaiting();
        int exclamationWaiting();
        bool spawning() const { return spawning_; }
        // Portable adapter for the PersonObject state field at original offset 0x1d8.
        void setPersonStates(std::vector<int> states);
    private:
        bool spawning_ = false;
        std::vector<int> personStates_;
    };
}
