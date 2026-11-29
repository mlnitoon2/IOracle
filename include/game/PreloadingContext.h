#pragma once
#include "game/Protocol.h"
#include "game/XMLToSQL.h"

namespace game {
    class PreloadingContext {
      public:
        enum class State { Idle, Connecting, Ready, Retry, UpdateRequired };
        HttpRequest tryConnect(const std::string& name, const std::string& udid);
        void gotLogin(bool success, const std::string& response);
        State state() const { return state_; }
        std::int64_t serverTime() const { return time_; }

      private:
        State state_ = State::Idle;
        std::int64_t time_ = 0;
    };
} // namespace game
