#include "game/PreloadingContext.h"
namespace game {
    HttpRequest PreloadingContext::tryConnect(const std::string& name, const std::string& udid) {
        state_ = State::Connecting;
        return protocol::login(name, udid);
    }
    void PreloadingContext::gotLogin(bool success, const std::string& response) {
        if (state_ != State::Connecting)
            return;
        if (!success) {
            state_ = State::Retry;
            return;
        }
        try {
            auto r = parseLogin(response);
            time_ = r.serverTime;
            state_ = r.accepted ? State::Ready : State::UpdateRequired;
        } catch (const std::exception&) {
            state_ = State::Retry;
        }
    }
} // namespace game
