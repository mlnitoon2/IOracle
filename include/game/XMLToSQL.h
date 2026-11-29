#pragma once
#include <string>
#include <vector>
#include <cstdint>
class PersistentData;

namespace game {
    struct Answer {
        int id;
        std::string text;
    };
    struct Question {
        int id, category, type;
        std::int64_t expires;
        std::string text;
        std::vector<Answer> answers;
    };
    struct AnswerKey {
        int questionId, answerId;
        std::int64_t activationDate;
        std::string source;
    };
    struct LoginReply {
        bool accepted = false;
        std::int64_t serverTime = 0;
        std::string version;
    };
    class XMLToSQL {
      public:
        static void adjustPlantInfo(const std::string& xml, PersistentData& data);
        static void adjustSettings(const std::string& xml, PersistentData& data);
        static std::vector<Question> insertNewQuestions(const std::string& xml);
        static std::vector<AnswerKey> insertNewAnswers(const std::string& xml);
    };
    LoginReply parseLogin(const std::string& xml);
} // namespace game
