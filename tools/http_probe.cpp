#include "game/PreloadingContext.h"
#include "sys/net/HttpClient.h"
#include <iostream>
int main(int argc, char** argv) {
    if (argc != 2)
        return 1;
    try {
        const std::string base(argv[1]);
        if (base.rfind("http://127.0.0.1:", 0) != 0 || base.back() != '/')
            return 2;
        game::PreloadingContext context;
        auto request = context.tryConnect("Oracle", "local-test");
        auto response = sys::net::httpRequest(base + request.endpoint, request.body);
        context.gotLogin(response.status == 200, response.body);
        if (context.state() != game::PreloadingContext::State::Ready ||
            context.serverTime() != 1700000000)
            return 3;
        auto q = game::protocol::questions();
        auto reply = sys::net::httpRequest(base + q.endpoint, q.body);
        auto questions = game::XMLToSQL::insertNewQuestions(reply.body);
        if (reply.status != 200 || questions.size() != 1 || questions[0].id != 10)
            return 4;
        std::cout << "Loopback login and question download succeeded\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 5;
    }
}
