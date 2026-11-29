#pragma once
#include <functional>
#include <vector>

namespace game {
    struct ActiveQuestion {
        int id;
        float remaining;
        bool expired = false;
        void onExpired(const std::function<void(int)>& emit);
    };
    class ActiveQuestionList {
      public:
        using Expired = std::function<void(int)>;
        void pushNewQuestion(int id, float seconds);
        void tick(float dt, const Expired& emit);
        const auto& questions() const { return questions_; }

      private:
        std::vector<ActiveQuestion> questions_;
    };
} // namespace game
