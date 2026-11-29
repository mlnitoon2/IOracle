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

      private:
        sqlite3* db_ = nullptr;
    };
} // namespace game
