#pragma once
#include "game/XMLToSQL.h"
#include <filesystem>
struct sqlite3;
namespace game {
    class ActiveQuestionList;
    class LocalDB {
      public:
        explicit LocalDB(const std::filesystem::path& path);
        ~LocalDB();
        LocalDB(const LocalDB&) = delete;
        LocalDB& operator=(const LocalDB&) = delete;
        void setupDB();
        void insertQuestions(const std::vector<Question>& questions, std::int64_t serverTime,
                             ActiveQuestionList& active);
        void insertAnswers(const std::vector<AnswerKey>& answers);
        std::vector<int> unansweredQuestions();
        // Original lua_sys query names, with explicit portable database ownership.
        int questionWager(int question);
        void setWager(int wager);
        void setActiveQuestion(int question);
        int activeQuestionID() const;
        bool questionHasAnswer(int question);
        bool haveCorrectPrediction(int question);
        int playerPrediction(int question);
        int correctAnswer(int question);
        void postPrediction(int question, int answer, int survey, std::int64_t time);

      private:
        sqlite3* db_ = nullptr;
        int activeQuestion_ = -1;
    };
} // namespace game
