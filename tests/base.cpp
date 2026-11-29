#include "game/ServerPoller.h"
#include "game/GameWorldContext.h"
#include <vector>
int main() {
    using P = game::ServerPoller;
    using R = P::Resource;
    std::int64_t now = 100000;
    std::vector<R> requests;
    P poller([&] { return now; }, [&](R r) { requests.push_back(r); });
    poller.tick(1000);
    if (!requests.empty())
        return 1;
    poller.setEnabled(true);
    poller.tick(0);
    if (requests != std::vector<R>{R::Questions, R::Answers, R::Settings, R::PlantInfo})
        return 2;
    requests.clear();
    now += 599;
    poller.tick(99999);
    if (!requests.empty())
        return 3;
    ++now;
    poller.tick(0);
    if (requests != std::vector<R>{R::Settings})
        return 4;
    requests.clear();
    now += 21000;
    poller.tick(0);
    if (requests != std::vector<R>{R::Questions, R::Answers, R::Settings, R::PlantInfo})
        return 5;
    requests.clear();
    poller.setEnabled(false);
    now += 99999;
    poller.tick(0);
    if (!requests.empty() || P::endpoint(R::Questions) != "activequestions.php")
        return 6;
    game::GameWorldContext world;
    world.startSpawning();
    world.setPersonStates({1, 4, 1, 0, 4, 2, 1});
    if (!world.spawning() || world.questionWaiting() != 3 || world.exclamationWaiting() != 2)
        return 7;
    world.stopSpawning();
    world.setPersonStates({});
    if (world.spawning() || world.questionWaiting() || world.exclamationWaiting())
        return 8;
    std::int64_t clock = 100;
    game::tools::ToolBox toolbox([&] { return clock; });
    toolbox.calibrateTime(500);
    clock += 20;
    if (toolbox.getLocalTime() != 120 || toolbox.getServerTime() != 520)
        return 9;
    game::objects::PersonObject a, partner;
    partner.setName("Partner");
    a.setSoulMatePtr(&partner);
    if (a.getSoulMatePtr() != &partner || a.partnerName() != "Partner")
        return 10;
    a.setFollowerState(game::objects::QUESTION_WAITING);
    if (!a.touchEnabled() || a.getFollowerState() != game::objects::QUESTION_WAITING)
        return 11;
    world.persistentData().pushQuestion(12);
    world.checkForNewQuestions();
    if (world.outOfStuffToDo())
        return 12;
    world.persistentData().removeQuestionID(12);
    world.checkForNewQuestions();
    world.toolBox().setStoryLock(true);
    if (!world.outOfStuffToDo() || world.toolBox().storyLocked())
        return 13;
    return 0;
}
