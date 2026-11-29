#pragma once
#include <string>
#include <vector>
#include <array>

namespace game {
    struct HttpRequest {
        std::string endpoint, body, output;
        bool isPost() const { return !body.empty(); }
    };
    namespace protocol {
        const char* baseURL();
        std::string url(const HttpRequest& request);
        HttpRequest questionResults(int question, bool masters);
        HttpRequest login(const std::string& name, const std::string& udid, bool preload = true);
        HttpRequest questions();
        HttpRequest answers(const std::vector<int>& unanswered);
        HttpRequest settings();
        HttpRequest plantInfo();
        HttpRequest storeDef();
        HttpRequest highScore(const std::string& udid, int days);
        HttpRequest rewards(const std::string& udid);
        HttpRequest prediction(int answer, int question, const std::string& udid, int survey);
        HttpRequest userQuestion(const std::string& question,
                                 const std::array<std::string, 4>& answers);
        HttpRequest surveyResults(int question);
    } // namespace protocol
} // namespace game
