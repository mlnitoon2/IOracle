#include "game/Protocol.h"
#include "game/ActiveQuestions.h"
int main() {
    using namespace game;
    using namespace protocol;
#if LOCALSERVER
    if (url(questions()) != "http://192.168.1.207:9060/activequestions.php")
        return 10;
#else
    if (url(questions()) != "http://webdev.bigbluebubble.com/iOracle/activequestions.php")
        return 10;
#endif
    if (questionResults(9, true).body != "qid=9")
        return 11;
    if (login("Oracle", "test").body != "name=Oracle&udid=test" || login("a", "b").output != "")
        return 1;
    if (answers({12, 34}).body != "12=answer&34=answer" || answers({}).isPost())
        return 2;
    if (prediction(2, 5, "device", 1).body != "answerID=2&questionID=5&UDID=device&surveyResult=1")
        return 3;
    if (userQuestion("Q", {"A", "B", "C", "D"}).body !=
        "question=Q&answer1=A&answer2=B&answer3=C&answer4=D")
        return 4;
    if (questions().isPost() || storeDef().endpoint != "store_def.bin" ||
        surveyResults(5).body != "qid=5")
        return 5;
    ActiveQuestionList active;
    active.pushNewQuestion(5, 2);
    active.pushNewQuestion(6, 0);
    std::vector<int> ids;
    auto emit = [&](int id) { ids.push_back(id); };
    active.tick(1, emit);
    if (ids != std::vector<int>{6})
        return 6;
    active.tick(1, emit);
    active.tick(100, emit);
    if (ids != std::vector<int>{6, 5})
        return 7;
    if (highScore("device", 7).body != "udid=device&days=7" ||
        highScore("device", 30).output != "highscore30.xml" ||
        rewards("device").body != "udid=device" || !rewards("device").isPost())
        return 12;
    return 0;
}
