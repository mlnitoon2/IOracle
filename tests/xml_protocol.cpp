#include "game/PreloadingContext.h"
#include "game/ServerData.h"
#include "game/LocalDB.h"
#include "game/ActiveQuestions.h"
#include "game/GameWorldContext.h"
int main() {
    game::PreloadingContext p;
    p.tryConnect("Test", "local");
    p.gotLogin(true, "<login><time>100</time><version>1.0</version></login>");
    if (p.state() != game::PreloadingContext::State::Ready || p.serverTime() != 100)
        return 1;
    p.tryConnect("Test", "local");
    p.gotLogin(true, "<login><time>100</time><version>2.0</version></login>");
    if (p.state() != game::PreloadingContext::State::UpdateRequired)
        return 2;
    auto qs = game::XMLToSQL::insertNewQuestions(
        "<qs><q i='1' c='2' e='120' t='0' q='Test?'><a i='3' a='Yes'/></q></qs>");
    if (qs.size() != 1 || qs[0].answers.size() != 1 || qs[0].answers[0].text != "Yes")
        return 3;
    auto a = game::XMLToSQL::insertNewAnswers("<answers><answer questionID='1' answerID='3' "
                                              "activationDate='120' source='test'/></answers>");
    if (a.size() != 1 || a[0].answerId != 3)
        return 4;
#ifdef IORACLE_SQLITE
    game::LocalDB db(":memory:");
    game::ActiveQuestionList active;
    db.insertQuestions(qs, 100, active);
    db.insertQuestions(qs, 100, active);
    db.insertAnswers(a);
    db.insertAnswers(a);
    if (active.questions().size() != 1 || active.questions()[0].remaining != 20 ||
        !db.unansweredQuestions().empty())
        return 5;
    db.setActiveQuestion(1);
    if (db.activeQuestionID() != 1 || db.questionWager(1) != 0 || db.playerPrediction(1) != -1)
        return 11;
    db.postPrediction(1, 3, 0, 100);
    db.setWager(5);
    if (db.questionWager(1) != 5 || !db.questionHasAnswer(1) || !db.haveCorrectPrediction(1) ||
        db.playerPrediction(1) != 3 || db.correctAnswer(1) != 3)
        return 12;
    db.postPrediction(1, 4, 0, 101);
    if (db.playerPrediction(1) != 3 || db.questionWager(1) != 5)
        return 13;
    db.postPrediction(2, 3, 0, 100);
    db.setActiveQuestion(2);
    db.setWager(1);
    if (db.questionHasAnswer(2) || db.haveCorrectPrediction(2) ||
        db.unansweredQuestions() != std::vector<int>{2})
        return 14;
    db.insertAnswers({{2, 4, 120, "test"}});
    if (!db.questionHasAnswer(2) || db.haveCorrectPrediction(2) || db.correctAnswer(2) != 4)
        return 15;
#endif
    auto settings = game::parseSettings("<s><d d='QuestionCost' v='10'/></s>");
    if (settings.at("QuestionCost") != 10)
        return 6;
    auto plants = game::parsePlantInfo("<ps><p i='1' pop='2' rr='3' rt='4' l='5' d='6'/></ps>");
    if (plants.size() != 1 || plants[0].rt != 4)
        return 7;
    auto rewards = game::parseRewards("<rewards><reward amount='4' message='Test'/></rewards>");
    if (rewards.size() != 1 || rewards[0].amount != 4)
        return 8;
    auto counts = game::parseLifeline("<lifeline><answer answerID='1' count='5'/></lifeline>");
    if (counts.size() != 1 || counts[0].count != 5)
        return 9;
    auto survey = game::parseSurvey(
        "<survey><answer answerID='1'/><answer answerID='1'/><answer answerID='2'/></survey>");
    if (survey[1] != 2 || survey[2] != 1)
        return 10;
    game::GameWorldContext world;
    std::vector<std::pair<std::string, int>> scores;
    int position = -1;
    world.readHighScore(
        "<highscores><highscore user='Alice' count='3'/><user position='0'/></highscores>", scores,
        position);
    if (scores.size() != 1 || scores[0].first != "Alice" || scores[0].second != 3 || position != 1)
        return 16;
    auto& data = world.persistentData();
    game::XMLToSQL::adjustPlantInfo("<ps><p i='1' pop='2' rr='3' rt='4' l='5' d='6'/></ps>", data);
    if (data.getPlantStoreInfo(1).rt != 4 || data.getPlantStoreInfo(1).pop != 2)
        return 17;
    game::XMLToSQL::adjustPlantInfo("<ps><p i='1' pop='9' rr='3' rt='4' l='5' d='6'/></ps>", data);
    if (data.getPlantStoreInfo(1).pop != 9)
        return 18;
    game::XMLToSQL::adjustSettings("<s><d d='ShowAds' v='1'/></s>", data);
    if (data.showAds() != 1)
        return 19;
    data.setRubies(10);
    data.addRubies(5);
    if (data.rubies() != 15)
        return 20;
    return 0;
}
