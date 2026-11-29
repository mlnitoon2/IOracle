#include <algorithm>
#include "game/ServerPoller.h"
#include "game/GameWorldContext.h"
#include "game/EyeInSky/EyeInSky.h"
#include "game/gameworld/objects/PlantObject.h"
#include "game/gameworld/tools/pathworld.h"
#include <list>
#include <vector>
#include <stdexcept>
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
    using namespace game::objects;
    ObjectContainer container;
    auto category = static_cast<CATEGORIES>(1), other = static_cast<CATEGORIES>(2);
    auto* question = container.addQuestionPerson(42, QUESTION_WAITING);
    if (!question || container.findPersonByQID(42) != question || container.population() != 1)
        return 14;
    container.addPeople(42, category, 5);
    if (container.findPersonByQID(42) || container.population(category) != 1)
        return 15;
    container.tick(.25f);
    if (container.population() != 1)
        return 16;
    container.tick(.01f);
    for (int i = 0; i < 4; ++i)
        container.tick(.26f);
    if (container.population(category) != 6)
        return 17;
    container.addFollower(category, 100, 0, "Test", "", 0);
    container.addFollower(other, 10, 0, "Other", "", 0);
    container.removePeople(category, 9);
    if (container.population(category) != 97 || container.population(other) != 10)
        return 18;
    container.tick(0);
    if (container.population() != 107)
        return 19;
    auto* protectedQuestion = container.addQuestionPerson(43, QUESTION_WAITING);
    protectedQuestion->setCategory(1);
    container.removePeople(category, 10000);
    container.tick(0);
    if (container.findPersonByQID(43) != protectedQuestion || container.population(category) != 1)
        return 20;
    container.removePerson(protectedQuestion);
    if (container.findPersonByQID(43) != protectedQuestion)
        return 21;
    container.tick(0);
    if (container.findPersonByQID(43))
        return 22;
    world.objects().addFollower(category, 10, 123, "Saved", "Partner", 0);
    world.objects().addQuestionPerson(99, QUESTION_WAITING);
    world.saveState();
    auto& data = world.persistentData();
    if (data.numFollowers() != 2 || data.followerData(0).denomination != 10 ||
        data.followerData(0).timestamp != 123 || data.followerData(0).name != "Saved" ||
        data.followerData(1).questionID != 99)
        return 23;
    world.saveState();
    if (data.numFollowers() != 2)
        return 24;
    data.clearFollowers();
    if (data.numFollowers() != 0)
        return 25;
    ObjectContainer merged;
    for (int i = 0; i < 10; ++i)
        merged.addFollower(category, 1, 0, "", "", 0);
    merged.tick(5.f);
    if (merged.people().size() != 10)
        return 26;
    merged.tick(.01f);
    if (merged.population() != 10)
        return 27;
    if (merged.people().size() != 10)
        return 28;
    for (int i = 0; i < 600 && merged.people().size() > 1; ++i) {
        merged.moveFollowers(.1f);
        if (merged.population() != 10)
            return 119;
        merged.tick(0);
    }
    if (merged.people().size() != 1 || merged.people().front()->visual().denomination != 10)
        return 120;
    merged.halfSplit(merged.people().front().get());
    if (merged.population() != 10 || merged.people().size() != 10)
        return 29;
    ObjectContainer relatives;
    auto* first = relatives.addFollower(category, 1, 0, "A", "", 0);
    auto* second = relatives.addFollower(category, 1, 0, "B", "", 0);
    relatives.refreshRelationships();
    if (first->getSoulMatePtr() != second || second->getSoulMatePtr() != first)
        return 30;
    relatives.removePerson(first);
    relatives.tick(0);
    if (second->getSoulMatePtr() || static_cast<int>(second->getRelationshipStatus()) != 5)
        return 31;
    ObjectContainer restored;
    auto* x = restored.addFollower(category, 1, 0, "X", "Y", 0);
    auto* y = restored.addFollower(category, 1, 0, "Y", "X", 0);
    restored.linkSoulMates();
    if (x->getSoulMatePtr() != y || y->getSoulMatePtr() != x)
        return 32;
    auto before = restored.population();
    restored.spawnChildren();
    if (restored.population() != before)
        return 33;
    restored.plantLove = 2;
    restored.loveFactorDenom = 2;
    restored.percentSpawnCap = 1;
    restored.spawnChildren();
    if (restored.population() != before + 2)
        return 34;
    game::GameWorldContext replay;
    const std::vector<std::array<int, 4>> history = {
        {100, 1, 3, 1}, {101, 1, 3, -1}, {102, 2, 1, 0}};
    replay.restorePredictions(history);
    if (replay.objects().population(category) != 4 || replay.objects().population(other) != 1 ||
        replay.objects().findPersonByQID(100) || replay.objects().findPersonByQID(101) ||
        !replay.objects().findPersonByQID(102))
        return 35;
    replay.restorePredictions(history);
    if (replay.objects().population() != 5)
        return 36;
    try {
        replay.restorePredictions({{100, 1, 0, 1}});
        return 37;
    } catch (const std::invalid_argument&) {
    }
    if (replay.objects().population() != 5)
        return 38;
    using namespace Pathfinder2D;
    PathWorld path(5, 5);
    if (!path.movablePosition(0, 0, false) || !path.placeablePosition(0, 0, false))
        return 39;
    path.setArea(static_cast<TILE_TYPE>(3), 2, 0, 1, 4);
    std::list<Pos> route;
    if (!path.getPath(0, 0, 4, 0, route, false) || route.size() != 12)
        return 40;
    for (auto pos : route)
        if (!path.movablePosition(int(pos.x), int(pos.y), false))
            return 41;
    path.setArea(static_cast<TILE_TYPE>(3), 2, 4, 1, 1);
    route.clear();
    if (path.getPath(0, 0, 4, 0, route, false) || !route.empty())
        return 42;
    if (!path.getPath(0, 0, 4, 0, route, true) || route.size() != 4)
        return 43;
    if (path.moveValid(1, 0, 2, 1, false) || !path.moveValid(1, 0, 2, 1, true))
        return 44;
    path.ChangeSize(6, 6);
    if (path.movablePosition(5, 5, false) || path.placeablePosition(2, 0, false) ||
        !path.placeablePosition(2, 0, true))
        return 45;
    PersistentData plantData;
    plantData.pushPlantStoreInfo({0, 0, 10, 3, 60, 1, 0});
    std::int64_t plantTime = 100;
    game::tools::ToolBox plantClock([&] { return plantTime; });
    PlantObject plant("plant1.xml", 0, 0, 0, 0, plantData, plantClock);
    plant.setNextRubySpawn(99);
    if (plant.nextRubySpawn() != 105)
        return 47;
    plantTime = 105;
    plant.tick(.1f);
    if (plant.ruby().enabled())
        return 48;
    plantTime = 106;
    plant.tick(.1f);
    if (!plant.ruby().enabled())
        return 49;
    plant.tick(.2f);
    if (plant.nextRubySpawn() != 166 || plant.ruby().alpha() == 127)
        return 50;
    plant.ruby().touchDown();
    plant.ruby().touchDown();
    if (plant.ruby().enabled() || plantData.rubies() != 3)
        return 51;
    plantTime = 166;
    plant.tick(.1f);
    if (plant.ruby().enabled())
        return 52;
    plantTime = 167;
    plant.tick(.1f);
    if (!plant.ruby().enabled())
        return 53;
    plant.setTempObject(true);
    plant.touchDown();
    plant.tick(.51f);
    if (!plant.dragging())
        return 54;
    plant.touchCancel();
    if (plant.dragging())
        return 55;
    game::GameWorldContext garden;
    garden.persistentData().setRubies(40);
    garden.persistentData().pushPlantStoreInfo({0, 0, 10, 3, 60, 1, 0});
    if (!garden.addTemporaryPlant(0, 2, 2) || garden.acceptPlant(50))
        return 56;
    garden.cancelPlant();
    if (garden.objects().plants().size() != 0 || garden.persistentData().rubies() != 40)
        return 57;
    if (!garden.addTemporaryPlant(0, 2, 2) || !garden.acceptPlant(25))
        return 58;
    if (garden.objects().land().size() != 37 || garden.persistentData().rubies() != 15 ||
        garden.addTemporaryPlant(0, 2, 2))
        return 59;
    garden.saveState();
    auto saved = garden.persistentData().plants;
    game::GameWorldContext loaded;
    loaded.restorePlants(saved, 15, garden.objects().saveTerrain());
    if (loaded.objects().land() != garden.objects().land() ||
        loaded.objects().plants().size() != 1 || loaded.persistentData().rubies() != 15)
        return 60;
    try {
        loaded.restorePlants({saved.front(), saved.front()}, 0);
        return 61;
    } catch (const std::invalid_argument&) {
    }
    if (loaded.objects().plants().size() != 1 || loaded.persistentData().rubies() != 15)
        return 62;
    game::GameWorldContext questionWorld;
    questionWorld.syncQuestioners({{900, 2}, {901, 3}});
    questionWorld.tick(1);
    if (questionWorld.questionWaiting() != 0)
        return 63;
    questionWorld.startSpawning();
    questionWorld.tick(.25f);
    if (questionWorld.questionWaiting() != 1 || !questionWorld.objects().findPersonByQID(900))
        return 64;
    questionWorld.tick(.25f);
    if (questionWorld.questionWaiting() != 2)
        return 65;
    questionWorld.syncQuestioners({{901, 3}});
    questionWorld.tick(.25f);
    if (questionWorld.questionWaiting() != 1 || questionWorld.objects().findPersonByQID(900))
        return 66;
    questionWorld.restorePredictions({{901, 3, 1, 0}});
    questionWorld.syncQuestioners({});
    questionWorld.tick(.25f);
    if (questionWorld.questionWaiting() != 0 || !questionWorld.objects().findPersonByQID(901))
        return 67;
    game::EyeInSky camera(320, 480, 0);
    if (camera.zoom() != .75f || camera.position().x != 160)
        return 68;
    camera.moveCam(30, -15, 0, true);
    if (camera.position().x != 200 || camera.position().y != 220)
        return 69;
    camera.zoomCamDeltaPerc(5);
    if (camera.zoom() != 1.f)
        return 70;
    camera.zoomCamDeltaPerc(.01f);
    if (camera.zoom() != .5f)
        return 71;
    camera.centerCam({160, 240});
    camera.tick(1);
    if (camera.position().x != 160 || camera.position().y != 240)
        return 72;
    game::GameWorldContext reveal;
    reveal.restorePredictions({{500, 1, 3, 2}});
    if (reveal.exclamationWaiting() != 1 || reveal.objects().population() != 1)
        return 73;
    reveal.restorePredictions({{500, 1, 3, 1}});
    if (reveal.exclamationWaiting() != 0 || reveal.objects().population() != 6)
        return 74;
    reveal.restorePredictions({{500, 1, 3, 1}});
    if (reveal.objects().population() != 6)
        return 75;
    game::GameWorldContext refreshed;
    refreshed.startSpawning();
    refreshed.syncQuestioners({{700, 1}, {701, 2}, {700, 1}});
    refreshed.tick(.25f);
    refreshed.tick(.25f);
    auto* live = refreshed.objects().findPersonByQID(700);
    if (!live || refreshed.questionWaiting() != 2)
        return 76;
    refreshed.restorePredictions({});
    if (refreshed.objects().findPersonByQID(700) != live || refreshed.questionWaiting() != 2)
        return 77;
    refreshed.restorePredictions({});
    if (refreshed.objects().findPersonByQID(700) != live)
        return 78;
    refreshed.restorePredictions({{701, 2, 1, 0}});
    if (refreshed.objects().findPersonByQID(700) != live || refreshed.questionWaiting() != 1)
        return 79;
    ObjectContainer wander;
    auto* aa = wander.addFollower(static_cast<CATEGORIES>(1), 1, 0, "A", "", 0);
    auto* bb = wander.addFollower(static_cast<CATEGORIES>(1), 1, 0, "B", "", 0);
    if (aa->visual().color != std::array<unsigned char, 3>{74, 240, 121})
        return 80;
    wander.moveFollowers(.1f);
    auto initial = aa->visual();
    for (int i = 0; i < 100; ++i)
        wander.moveFollowers(.1f);
    auto moved = aa->visual();
    if (initial.x == moved.x && initial.y == moved.y)
        return 81;
    if (aa->getSoulMatePtr() != bb || !aa->visual().coupled || wander.population() != 2)
        return 82;
    if (wander.maxNumPeople(plantData) != 100)
        return 83;
    game::GameWorldContext tutorialWorld;
    tutorialWorld.syncQuestioners({{9010, 1}, {9011, 2}, {9012, 3}});
    tutorialWorld.tick(1.f);
    if (tutorialWorld.questionWaiting() != 0)
        return 84;
    tutorialWorld.startSpawning(true);
    tutorialWorld.tick(0);
    if (tutorialWorld.questionWaiting() != 1 || tutorialWorld.spawning())
        return 85;
    tutorialWorld.tick(1);
    if (tutorialWorld.questionWaiting() != 1)
        return 86;
    tutorialWorld.restorePredictions({{9010, 1, 1, 0}});
    tutorialWorld.syncQuestioners({{9011, 2}, {9012, 3}});
    tutorialWorld.startSpawning();
    tutorialWorld.tick(0);
    if (tutorialWorld.questionWaiting() != 1 || !tutorialWorld.objects().findPersonByQID(9011))
        return 87;
    tutorialWorld.tick(.25f);
    if (tutorialWorld.questionWaiting() != 2)
        return 88;
    game::GameWorldContext emptyTutorial;
    emptyTutorial.startSpawning(true);
    emptyTutorial.tick(1);
    if (emptyTutorial.questionWaiting() != 0)
        return 89;
    emptyTutorial.syncQuestioners({{9020, 4}});
    emptyTutorial.tick(.25f);
    if (emptyTutorial.questionWaiting() != 1 || emptyTutorial.spawning())
        return 90;
    emptyTutorial.syncQuestioners({{9021, 5}});
    emptyTutorial.tick(0);
    if (emptyTutorial.questionWaiting() != 1 || !emptyTutorial.objects().findPersonByQID(9021) ||
        emptyTutorial.objects().findPersonByQID(9020))
        return 91;
    ObjectContainer frontier;
    frontier.recalculateEdges();
    if (frontier.edges().size() != 10)
        return 92;
    for (auto [x, y] : frontier.edges()) {
        if (frontier.land().count({x, y}))
            return 93;
        if (!frontier.land().count({x - 1, y}) && !frontier.land().count({x + 1, y}) &&
            !frontier.land().count({x, y - 1}) && !frontier.land().count({x, y + 1}))
            return 94;
    }
    if (garden.objects().land() != loaded.objects().land())
        return 95;
    game::GameWorldContext economy;
    economy.setQuestionCost(10);
    if (economy.getQuestionCost() != 10)
        return 96;
    try {
        economy.setQuestionCost(-1);
        return 97;
    } catch (const std::invalid_argument&) {
    }
    if (economy.getQuestionCost() != 10 || aa->visual().name != "A" || aa->visual().partner != "B")
        return 98;
    auto originalName = game::tools::ToolBox::getRandomName(123u);
    if (originalName.empty() || originalName.find(' ') == std::string::npos ||
        originalName != game::tools::ToolBox::getRandomName(123u))
        return 99;
    game::GameWorldContext nameWorld;
    nameWorld.restorePredictions({{5000, 2, 2, 1}});
    std::vector<std::string> names;
    for (const auto& p : nameWorld.objects().people())
        names.push_back(p->visual().name);
    if (names.size() != 4 ||
        std::any_of(names.begin(), names.end(), [](const auto& n) { return n.empty(); }))
        return 100;
    game::GameWorldContext nameReplay;
    nameReplay.restorePredictions({{5000, 2, 2, 1}});
    std::vector<std::string> replayNames;
    for (const auto& p : nameReplay.objects().people())
        replayNames.push_back(p->visual().name);
    if (replayNames != names)
        return 101;
    // A persisted civilization survives history transitions and restart.
    nameWorld.objects().refreshRelationships();
    auto snapshot = nameWorld.savePopulation();
    game::GameWorldContext persisted;
    persisted.loadPopulation(snapshot);
    if (persisted.objects().population() != 4 || persisted.savePopulation() != snapshot)
        return 102;
    auto* oldPerson = persisted.objects().people().front().get();
    persisted.objects().addFollower(static_cast<CATEGORIES>(4), 1, 1234, "New Child", "", 0);
    persisted.restorePredictions({{5000, 2, 2, 1}, {5001, 3, 1, 0}});
    if (persisted.objects().population() != 6 ||
        persisted.objects().people().front().get() != oldPerson)
        return 103;
    persisted.restorePredictions({{5000, 2, 2, 1}, {5001, 3, 1, 1}});
    if (persisted.objects().population() != 7)
        return 104;
    auto updated = persisted.savePopulation();
    try {
        persisted.loadPopulation(updated + "junk");
        return 105;
    } catch (const std::invalid_argument&) {
    }
    if (persisted.savePopulation() != updated)
        return 106;
    std::int64_t fakeNow = 1000000;
    persisted.toolBox() = game::tools::ToolBox([&] { return fakeNow; });
    persisted.objects().plantLove = 1;
    persisted.objects().loveFactorDenom = 1;
    persisted.objects().percentSpawnCap = 1;
    persisted.startSpawning();
    if (!persisted.reproduceIfDue() || persisted.nextBirth() != fakeNow + 86400)
        return 107;
    if (persisted.reproduceIfDue())
        return 108;
    fakeNow += 86400;
    if (!persisted.reproduceIfDue() || persisted.objects().population() != 14)
        return 109;
    auto afterBirth = persisted.savePopulation();
    game::GameWorldContext birthReload;
    birthReload.loadPopulation(afterBirth);
    if (birthReload.objects().population() != 14 || birthReload.nextBirth() != fakeNow + 86400)
        return 110;
    // Pass 24 snapshots without anniversaries remain readable.
    game::GameWorldContext oldSave;
    oldSave.loadPopulation("IORACLE_POPULATION_1 0 0\n0\n");
    if (oldSave.objects().population() != 0)
        return 111;
    auto coupleSnapshot = nameWorld.savePopulation();
    game::GameWorldContext coupleReload;
    coupleReload.loadPopulation(coupleSnapshot);
    for (const auto& p : coupleReload.objects().people())
        if (p->getSoulMatePtr()) {
            if (p->visual().anniversary <= 0 ||
                p->visual().anniversary != p->getSoulMatePtr()->visual().anniversary)
                return 112;
        }
    bool newborn = false;
    for (const auto& p : persisted.objects().people())
        if (p->visual().newbornAge == 0)
            newborn = true;
    if (!newborn)
        return 113;
    ObjectContainer arrivals;
    auto* arrived = arrivals.addPerson(3, 2);
    arrivals.moveFollowers(0);
    if (arrived->visual().x != 3 || arrived->visual().y != 2)
        return 114;
    auto* blocked = arrivals.addPerson(0, 0);
    arrivals.moveFollowers(0);
    if (blocked->visual().x == 0 && blocked->visual().y == 0)
        return 115;
    ObjectContainer protectedCouple;
    auto* pairA = protectedCouple.addFollower(category, 1, 0, "Pair A", "", 0);
    auto* pairB = protectedCouple.addFollower(category, 1, 0, "Pair B", "", 0);
    protectedCouple.refreshRelationships();
    protectedCouple.addFollower(category, 1, 0, "Single", "", 0);
    protectedCouple.removePeople(category, 2);
    protectedCouple.tick(0);
    if (protectedCouple.population() != 2 || pairA->getSoulMatePtr() != pairB)
        return 116;
    game::GameWorldContext removedResult;
    auto* resultPerson = removedResult.objects().addQuestionPerson(123, EXCLAMATION_WAITING);
    removedResult.objects().removePerson(resultPerson);
    if (removedResult.exclamationWaiting() != 0)
        return 117;
    try {
        removedResult.restorePredictions({{123, 6, 1, 0}});
        return 118;
    } catch (const std::invalid_argument&) {
    }
    game::GameWorldContext gathering;
    gathering.restorePredictions({});
    for (int i = 0; i < 10; ++i)
        gathering.objects().addFollower(category, 1, 0, "", "", 0);
    gathering.objects().HandleDenom();
    gathering.objects().moveFollowers(.1f);
    game::GameWorldContext gatheringReload;
    gatheringReload.loadPopulation(gathering.savePopulation());
    if (gatheringReload.objects().population() != 10)
        return 121;
    gathering.objects().removePeople(category, 2);
    gathering.objects().tick(0);
    if (gathering.objects().population() != 8)
        return 122;
    ObjectContainer editor;
    if (!editor.editTerrain(1, 5, 2) || !editor.land().count({5, 2}) ||
        !editor.editTerrain(3, 5, 2) || !editor.paths().count({5, 2}) ||
        editor.editTerrain(1, 31, 31) || editor.editTerrain(2, 0, 0))
        return 124;
    auto editedTerrain = editor.saveTerrain();
    ObjectContainer editorReload;
    if (!editorReload.restoreTerrain(editedTerrain) ||
        editorReload.saveTerrain() != editedTerrain || !editorReload.editTerrain(2, 5, 2) ||
        editorReload.land().count({5, 2}) || editorReload.restoreTerrain("bad"))
        return 125;
    auto gardenTerrain = garden.objects().saveTerrain();
    game::GameWorldContext gardenEditorReload;
    gardenEditorReload.restorePlants(saved, 15, gardenTerrain);
    if (gardenEditorReload.objects().saveTerrain() != gardenTerrain ||
        gardenEditorReload.objects().editTerrain(2, 2, 2) ||
        gardenEditorReload.objects().editTerrain(3, 2, 2))
        return 127;
    // New plant purchases use a weighted frontier, while old saves
    // still reconstruct the nearest-first layout.
    game::GameWorldContext legacyGarden;
    legacyGarden.restorePlants(saved, 15);
    if (legacyGarden.objects().land().size() != 37 || !legacyGarden.objects().land().count({2, 2}))
        return 131;
    game::GameWorldContext queued;
    queued.restorePredictions({{6000, 1, 3, 2}});
    queued.restorePredictions({{6000, 1, 3, 1}}, true);
    if (queued.objects().population() != 1 || queued.objects().pendingCount() != 5)
        return 132;
    auto pendingSnapshot = queued.savePopulation();
    game::GameWorldContext pendingReload;
    pendingReload.loadPopulation(pendingSnapshot);
    if (pendingReload.savePopulation() != pendingSnapshot)
        return 133;
    pendingReload.restorePredictions({{6000, 1, 3, 1}}, true);
    pendingReload.tick(.25f);
    if (pendingReload.objects().population() != 1)
        return 134;
    pendingReload.tick(.01f);
    if (pendingReload.objects().population() != 2 || pendingReload.objects().pendingCount() != 4)
        return 135;
    for (int i = 0; i < 4; ++i)
        pendingReload.tick(.26f);
    if (pendingReload.objects().population() != 6 || pendingReload.objects().pendingCount() != 0)
        return 136;
    queued.objects().removePeople(category, 3);
    queued.objects().tick(0);
    if (queued.objects().population() + queued.objects().pendingCount() != 3)
        return 137;
    if (saved.front().footprint != 2 || garden.objects().plantPlaceable(3, 3) ||
        garden.objects().editTerrain(2, 3, 3) || garden.objects().editTerrain(3, 3, 2))
        return 140;
    auto oldPlant = saved.front();
    oldPlant.footprint = 1;
    game::GameWorldContext legacyFootprint;
    legacyFootprint.restorePlants({oldPlant}, 15);
    if (legacyFootprint.objects().plants().front()->state().footprint != 1)
        return 141;
    auto overlapping = saved.front();
    overlapping.x = 3;
    try {
        game::GameWorldContext invalidFootprint;
        invalidFootprint.restorePlants({saved.front(), overlapping}, 15, gardenTerrain);
        return 142;
    } catch (const std::invalid_argument&) {
    }
    auto* animated = wander.addFollower(category, 1, 0, "Animated", "", 0);
    wander.moveFollowers(.1f);
    animated->setFollowerState(EXCLAMATION_WAITING);
    wander.moveFollowers(.1f);
    if (animated->visual().dx != 0 || animated->visual().dy != 0 ||
        animated->visual().animationAge != 0)
        return 143;
    wander.moveFollowers(.2f);
    if (animated->visual().animationAge <= 0)
        return 144;
    animated->setFollowerState(static_cast<FOLLOWER_STATES>(0));
    if (animated->visual().animationAge != 0)
        return 145;
    ObjectContainer storyWorld;
    auto* storyA = storyWorld.addFollower(category, 1, 0, "Story A", "", 0);
    auto* storyB = storyWorld.addFollower(category, 1, 0, "Story B", "", 0);
    storyWorld.refreshRelationships();
    storyWorld.moveFollowers(.1f);
    if (!storyWorld.beginFollowerStory(storyA->visual().runtimeID))
        return 156;
    const auto old = storyA->visual();
    storyWorld.moveFollowers(1.f);
    if (!storyA->visual().storyPose || !storyB->visual().storyPose || storyA->visual().x != old.x ||
        storyA->visual().y != old.y || storyA->visual().dx != 0 || storyA->visual().dy != 0)
        return 157;
    storyWorld.endFollowerStory();
    if (storyA->visual().storyPose || storyB->visual().storyPose)
        return 158;
    return 0;
}
