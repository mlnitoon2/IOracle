#include "game/PreloadingContext.h"
#include "game/ServerData.h"
#include "game/GameWorldContext.h"
#include "sys/net/HttpClient.h"
#include <iostream>
#include <stdexcept>
#include <set>
int main(int argc, char** argv) {
    if (argc != 2)
        return 1;
    try {
        const std::string base(argv[1]);
        if (base.rfind("http://127.0.0.1:", 0) != 0 || base.back() != '/')
            return 2;
        using namespace game;
        std::set<std::string> covered;
        auto send = [&](const HttpRequest& req, int expected = 200) {
            auto reply = sys::net::httpRequest(base + req.endpoint, req.body);
            if (reply.status != expected)
                throw std::runtime_error(req.endpoint + " HTTP " + std::to_string(reply.status));
            if (expected == 200)
                covered.insert(req.endpoint);
            return reply.body;
        };
        PreloadingContext context;
        auto login = context.tryConnect("Oracle", "local-test");
        context.gotLogin(true, send(login));
        if (context.state() != PreloadingContext::State::Ready || context.serverTime() <= 0)
            return 3;
        auto qs = XMLToSQL::insertNewQuestions(send(protocol::questions()));
        if (qs.size() != 1 || qs[0].id != 1 || qs[0].answers.size() != 2)
            return 4;
        if (parseSettings(send(protocol::settings())).size() != 4)
            return 6;
        if (parsePlantInfo(send(protocol::plantInfo())).size() != 12)
            return 7;
        if (send(protocol::storeDef()).size() != 3244)
            return 8;
        send(protocol::prediction(1, 1, "local-test", 0));
        send(protocol::prediction(1, 1, "local-test", 0));
        send(protocol::prediction(2, 1, "local-test", 0), 409);
        send(protocol::prediction(2, 1, "local-test", 1));
        if (parseSurvey(send(protocol::surveyResults(1)))[2] != 1)
            return 9;
        auto audience = parseLifeline(send(protocol::questionResults(1, false)));
        if (audience.size() != 1 || audience[0].answerID != 1 || audience[0].count != 1)
            return 10;
        auto masters = parseLifeline(send(protocol::questionResults(1, true)));
        if (masters.size() != 1 || masters[0].answerID != 1 || masters[0].count != 1)
            return 11;
        auto keys = XMLToSQL::insertNewAnswers(send(protocol::answers({2, 1})));
        if (keys.size() != 1 || keys[0].questionId != 2 || keys[0].answerId != 1)
            return 12;
        if (!XMLToSQL::insertNewAnswers(send(protocol::answers({}))).empty())
            return 13;
        GameWorldContext world;
        std::vector<std::pair<std::string, int>> scores;
        int position = 0;
        for (int days : {7, 30}) {
            world.readHighScore(send(protocol::highScore("local-test", days)), scores, position);
            if (position != 1 || scores.empty() || scores[0].first != "Oracle")
                return 14;
        }
        auto rewards = parseRewards(send(protocol::rewards("local-test")));
        if (rewards.size() != 1 || rewards[0].amount != 17 ||
            !parseRewards(send(protocol::rewards("local-test"))).empty())
            return 15;
        send(protocol::userQuestion("Example%3F", {"A%26B", "C", "", ""}));
        if (covered.size() != 13)
            return 16;
        std::cout
            << "All 13 known HTTP endpoints passed native transport against replacement server\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 5;
    }
}
