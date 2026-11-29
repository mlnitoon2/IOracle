#include "game/Protocol.h"
#include <stdexcept>

namespace game::protocol {
    const char* baseURL() {
#if LOCALSERVER
        return "http://192.168.1.207:9060/";
#else
        return "http://webdev.bigbluebubble.com/iOracle/";
#endif
    }
    std::string url(const HttpRequest& request) {
        return std::string(baseURL()) + request.endpoint;
    }
    HttpRequest questionResults(int question, bool masters) {
        return {masters ? "questionmasters.php" : "questionresults.php",
                "qid=" + std::to_string(question), "questionresults.xml"};
    }
    // The native client concatenates these strings without URL escaping. Preserve
    // that wire layout; callers must supply form-safe or pre-escaped text.
    HttpRequest login(const std::string& name, const std::string& udid, bool preload) {
        return {"login.php", "name=" + name + "&udid=" + udid, preload ? "" : "login.xml"};
    }
    HttpRequest questions() { return {"activequestions.php", "", "activequestions.xml"}; }
    HttpRequest answers(const std::vector<int>& ids) {
        std::string body;
        for (int id : ids) {
            if (!body.empty())
                body += '&';
            body += std::to_string(id) + "=answer";
        }
        return {"answers.php", body, "answers.xml"};
    }
    HttpRequest settings() { return {"settings.php", "", "settings.xml"}; }
    HttpRequest plantInfo() { return {"plantinfo.php", "", "plantinfo.xml"}; }
    HttpRequest highScore(const std::string& udid, int days) {
        if (days != 7 && days != 30)
            throw std::invalid_argument("Invalid leaderboard period");
        return {"highscore.php", "udid=" + udid + "&days=" + std::to_string(days),
                days == 7 ? "highscore.xml" : "highscore30.xml"};
    }
    HttpRequest rewards(const std::string& udid) {
        return {"rewards.php", "udid=" + udid, "rewards.xml"};
    }
    HttpRequest storeDef() { return {"store_def.bin", "", "store_def.bin"}; }
    HttpRequest prediction(int answer, int question, const std::string& udid, int survey) {
        return {"postpredictions.php",
                "answerID=" + std::to_string(answer) + "&questionID=" + std::to_string(question) +
                    "&UDID=" + udid + "&surveyResult=" + std::to_string(survey),
                "postprediction.xml"};
    }
    HttpRequest userQuestion(const std::string& question,
                             const std::array<std::string, 4>& answers) {
        return {"postuserquestions.php",
                "question=" + question + "&answer1=" + answers[0] + "&answer2=" + answers[1] +
                    "&answer3=" + answers[2] + "&answer4=" + answers[3],
                "postprediction.xml"};
    }
    HttpRequest surveyResults(int question) {
        return {"surveyresults.php", "qid=" + std::to_string(question), "surveyresults.xml"};
    }
} // namespace game::protocol
