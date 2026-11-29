#include "game/ActiveQuestions.h"
#include <cmath>
#include <stdexcept>

namespace game {
    void ActiveQuestion::onExpired(const std::function<void(int)>& emit) {
        if (expired)
            return;
        expired = true;
        if (emit)
            emit(id);
    }
    void ActiveQuestionList::pushNewQuestion(int id, float seconds) {
        if (!std::isfinite(seconds))
            throw std::invalid_argument("Nonfinite question timer");
        questions_.push_back({id, seconds, false});
    }
    void ActiveQuestionList::tick(float dt, const Expired& emit) {
        if (!std::isfinite(dt) || dt < 0)
            throw std::invalid_argument("Invalid question tick");
        // Collect before emitting: receivers may append questions.
        std::vector<int> expired;
        for (auto& question : questions_) {
            if (question.expired)
                continue;
            question.remaining -= dt;
            if (question.remaining <= 0)
                question.onExpired([&](int id) { expired.push_back(id); });
        }
        if (emit)
            for (int id : expired)
                emit(id);
    }
} // namespace game
