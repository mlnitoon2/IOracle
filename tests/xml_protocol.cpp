#include "game/PreloadingContext.h"
#include "game/LocalDB.h"
#include "game/ActiveQuestions.h"
int main(){
    game::PreloadingContext p;
    p.tryConnect("Test","local");
    p.gotLogin(true,"<login><time>100</time><version>1.0</version></login>");
    if(p.state()!=game::PreloadingContext::State::Ready || p.serverTime()!=100)return 1;
    p.tryConnect("Test","local");p.gotLogin(true,"<login><time>100</time><version>2.0</version></login>");
    if(p.state()!=game::PreloadingContext::State::UpdateRequired)return 2;
    auto qs=game::XMLToSQL::insertNewQuestions("<qs><q i='1' c='2' e='120' t='0' q='Test?'><a i='3' a='Yes'/></q></qs>");
    if(qs.size()!=1 || qs[0].answers.size()!=1 || qs[0].answers[0].text!="Yes")return 3;
    auto a=game::XMLToSQL::insertNewAnswers("<answers><answer questionID='1' answerID='3' activationDate='120' source='test'/></answers>");
    if(a.size()!=1 || a[0].answerId!=3)return 4;
#ifdef IORACLE_SQLITE
    game::LocalDB db(":memory:");game::ActiveQuestionList active;
    db.insertQuestions(qs,100,active);db.insertQuestions(qs,100,active);
    db.insertAnswers(a);db.insertAnswers(a);
    if(active.questions().size()!=1 || active.questions()[0].remaining!=20 || !db.unansweredQuestions().empty())return 5;
#endif
    return 0;
}
