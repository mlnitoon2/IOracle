#include "game/iOracleStartup.h"
#include "sys/android/Presenter.h"
#include "sys/File.h"
#include <android/log.h>
#include <jni.h>
#include <memory>
#include <chrono>
#include <algorithm>
#include "game/PreloadingContext.h"
#include "game/ActiveQuestions.h"
#include "game/GameWorldContext.h"
#include <limits>
#include <optional>
#include <set>
#include <mutex>
#include <atomic>
#include <fstream>
#include <filesystem>
#include "sys/store/StoreData.h"
#include "game/WorldPreview.h"
#include "game/OriginalLua.h"
#include "game/ServerData.h"

namespace {
    sys::android::Presenter presenter;
    std::uint64_t presentedRevision = 0;
    std::unique_ptr<iOracleStartup> startup;
    std::chrono::steady_clock::time_point previous;
    std::unique_ptr<game::WorldPreview> world;
    std::atomic<bool> worldReady{false};
    std::mutex catalogMutex;
    sys::store::StoreData catalog;
    bool downloadedCatalog = false;
    std::optional<game::Question> selectedQuestion;
    int selectedAnswer = -1;
    std::mutex networkMutex;
    game::PreloadingContext preload;
    game::ActiveQuestionList activeQuestions;
    game::GameWorldContext gameWorld;
    std::unique_ptr<game::OriginalLua> originalLua;
    bool liveLuaEnabled = true;
    std::uint64_t luaTouchedQuestion = 0;
    constexpr std::uint64_t mainMenuBounceID = 1;
    bool mainMenuBouncing = false;
    // All calls run under networkMutex, alongside the other Lua adapters.
    void stopMainMenuBounce() {
        if (originalLua && mainMenuBouncing) {
            try {
                originalLua->forgetBounce(mainMenuBounceID);
            } catch (const std::exception&) {
            }
        }
        mainMenuBouncing = false;
    }
    // Called under networkMutex. Java remains authoritative for actual charges and UI navigation.
    void closeLuaQuestion() {
        if (originalLua && luaTouchedQuestion) {
            try {
                originalLua->closeQuestion(luaTouchedQuestion);
            } catch (const std::exception& e) {
                __android_log_print(ANDROID_LOG_WARN, "IOracle", "Question close Lua: %s",
                                    e.what());
            }
        }
        luaTouchedQuestion = 0;
    }
    std::vector<game::Question> downloadedQuestions;
    std::set<int> predictedIDs;
    int panelSerial = -100;
    int displayedRubies = 0;
    std::int64_t lastQuestionTick = 0;
    std::filesystem::path populationPath;
    bool populationLoaded = false, settingsLoaded = false, plantsLoaded = false;
    std::chrono::steady_clock::time_point nextPopulationSave;
    void savePopulation() {
        if (!populationLoaded || populationPath.empty())
            return;
        auto contents = gameWorld.savePopulation();
        if (contents.empty())
            return;
        auto tmp = populationPath;
        tmp += ".tmp";
        {
            std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
            out.write(contents.data(), static_cast<std::streamsize>(contents.size()));
            out.flush();
            if (!out)
                throw std::runtime_error("Population save write failed");
            out.close();
            if (!out)
                throw std::runtime_error("Population save close failed");
        }
        std::filesystem::rename(tmp, populationPath);
    }
    void trySavePopulation() {
        try {
            savePopulation();
        } catch (const std::exception& e) {
            __android_log_print(ANDROID_LOG_WARN, "IOracle", "Population save: %s", e.what());
        }
    }
} // namespace

extern "C" JNIEXPORT jstring JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeStart(JNIEnv* env, jclass, jstring root) {
    presenter.contextCreated();
    presentedRevision = 0;
    startup.reset();
    world.reset();
    selectedQuestion.reset();
    selectedAnswer = -1;
    if (!root)
        return env->NewStringUTF("Missing asset root");
    const char* raw = env->GetStringUTFChars(root, nullptr);
    if (!raw)
        return nullptr;
    std::string path(raw);
    env->ReleaseStringUTFChars(root, raw);
    try {
        __android_log_print(ANDROID_LOG_INFO, "IOracle",
                            "Startup: loading original splash and menus");
        auto game = std::make_unique<iOracleStartup>();
        sys::File::setSaveDir((std::filesystem::path(path).parent_path() / "save").string());
        game->load(path);
        {
            std::lock_guard<std::mutex> lock(networkMutex);
            stopMainMenuBounce();
            originalLua.reset();
            luaTouchedQuestion = 0;
            liveLuaEnabled = true;
            gameWorld.setLiveWagerRule([](std::uint64_t id, int wager, bool correct) {
                if (originalLua) {
                    try {
                        if (liveLuaEnabled)
                            if (auto value = originalLua->settleQuestion(id, wager, correct))
                                return *value;
                        if (auto value = originalLua->wagerCount(wager, correct))
                            return *value;
                    } catch (const std::exception& e) {
                        __android_log_print(ANDROID_LOG_WARN, "IOracle", "Wager Lua: %s", e.what());
                    }
                }
                return correct ? 2 * wager - 1 : wager - 1;
            });
            try {
                originalLua = std::make_unique<game::OriginalLua>(path);
                for (const auto& message : originalLua->diagnostics())
                    __android_log_print(ANDROID_LOG_WARN, "IOracle", "Original Lua: %s",
                                        message.c_str());
                __android_log_print(ANDROID_LOG_INFO, "IOracle",
                                    "Original Lua: %zu scripts compiled",
                                    originalLua->compiledScripts());
            } catch (const std::exception& e) {
                __android_log_print(ANDROID_LOG_WARN, "IOracle", "Original Lua: %s", e.what());
            }
        }
        {
            std::lock_guard<std::mutex> lock(catalogMutex);
            if (!downloadedCatalog)
                catalog = sys::store::StoreData::load(std::filesystem::path(path) /
                                                      "xml_bin/store_def.bin");
            __android_log_print(ANDROID_LOG_INFO, "IOracle", "Store groups: %zu",
                                catalog.itemGroup.size());
        }
        __android_log_print(ANDROID_LOG_INFO, "IOracle",
                            "Startup: loading world atlas and animation resources");
        auto preview = std::make_unique<game::WorldPreview>();
        preview->load(path);
        world = std::move(preview);
        // The server question catalog and local prediction history gate entry.
        for (const auto& path : game->missingImages())
            __android_log_print(ANDROID_LOG_WARN, "IOracle", "Missing startup texture: %s",
                                path.c_str());
        for (const auto& entry : game->menuErrors())
            __android_log_print(ANDROID_LOG_WARN, "IOracle", "Menu %s: %s", entry.first.c_str(),
                                entry.second.c_str());
        __android_log_print(ANDROID_LOG_INFO, "IOracle", "Parsed %zu original menus",
                            game->menus().size());
        startup = std::move(game);
        previous = std::chrono::steady_clock::now();
        return nullptr;
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_ERROR, "IOracle", "%s", e.what());
        return env->NewStringUTF(e.what());
    }
}

extern "C" JNIEXPORT void JNICALL Java_com_bigbluebubble_ioracle_OracleActivity_nativeDraw(JNIEnv*,
                                                                                           jclass,
                                                                                           jint w,
                                                                                           jint h) {
    if (!startup || w <= 0 || h <= 0)
        return;
    try {
        auto now = std::chrono::steady_clock::now();
        float dt = std::min(.25f, std::chrono::duration<float>(now - previous).count());
        startup->tick(dt);
        previous = now;
        if (world && worldReady.load() && startup->phase() == iOracleStartup::Phase::Ready) {
            int followerSprites = 0;
            std::set<std::pair<int, int>> land, paths;
            std::vector<PersistentData::PlantState> plants;
            std::vector<int> questionIDs, resultIDs;
            std::vector<game::objects::PersonObject::Visual> followers;
            int population = 0, balance = 0, capacity = 100;
            {
                std::lock_guard<std::mutex> lock(networkMutex);
                const auto serverNow = gameWorld.toolBox().getServerTime();
                std::vector<std::pair<int, int>> active;
                for (const auto& q : downloadedQuestions) {
                    if (q.expires > serverNow && !predictedIDs.count(q.id))
                        active.emplace_back(q.id, q.category);
                    if (active.size() == 12)
                        break;
                }
                gameWorld.syncQuestioners(active);
                gameWorld.tick(dt);
                bool birth = settingsLoaded && plantsLoaded && gameWorld.reproduceIfDue();
                if (birth || now >= nextPopulationSave) {
                    trySavePopulation();
                    nextPopulationSave = now + std::chrono::seconds(60);
                }
                land = gameWorld.objects().land();
                paths = gameWorld.objects().paths();
                for (const auto& plant : gameWorld.objects().plants())
                    plants.push_back(plant->state());
                for (const auto& person : gameWorld.objects().people()) {
                    if (person->deleted())
                        continue;
                    followers.push_back(person->visual());
                    if (person->getFollowerState() == game::objects::QUESTION_WAITING)
                        questionIDs.push_back(person->getQuestionID());
                    else if (person->getFollowerState() == game::objects::EXCLAMATION_WAITING)
                        resultIDs.push_back(person->getQuestionID());
                    else
                        ++followerSprites;
                }
                if (originalLua && liveLuaEnabled) {
                    try {
                        originalLua->syncQuestions(followers);
                        originalLua->syncFollowers(followers);
                        for (auto& person : followers)
                            if (person.question >= 0)
                                person.luaQuestionPose =
                                    originalLua->questionPose(person.runtimeID).value_or(0);
                    } catch (const std::exception& e) {
                        liveLuaEnabled = false;
                        __android_log_print(ANDROID_LOG_WARN, "IOracle",
                                            "Live follower Lua disabled: %s", e.what());
                    }
                }
                if (mainMenuBouncing) {
                    if (!world->mainMenuActive())
                        stopMainMenuBounce();
                    else {
                        try {
                            auto bounce =
                                originalLua->bounceTick(mainMenuBounceID, std::min(dt, .1f));
                            if (bounce)
                                world->setMainMenuScale(bounce->active ? float(bounce->scale)
                                                                       : 1.f);
                            if (!bounce || !bounce->active)
                                stopMainMenuBounce();
                        } catch (const std::exception& e) {
                            stopMainMenuBounce();
                            world->setMainMenuScale(1);
                            __android_log_print(ANDROID_LOG_WARN, "IOracle", "Main menu bounce: %s",
                                                e.what());
                        }
                    }
                }
                followerSprites = std::min(24, followerSprites);
                population = static_cast<int>(
                    std::min<std::int64_t>(INT32_MAX, gameWorld.objects().population()));
                capacity = gameWorld.objects().maxNumPeople(gameWorld.persistentData());
                balance = displayedRubies;
                if (serverNow > lastQuestionTick) {
                    activeQuestions.tick(float(serverNow - lastQuestionTick), [](int id) {
                        gameWorld.persistentData().removeQuestionID(id);
                        gameWorld.checkForNewQuestions();
                        if (selectedQuestion && selectedQuestion->id == id)
                            selectedQuestion.reset();
                    });
                    lastQuestionTick = serverNow;
                }
                if (selectedQuestion && selectedQuestion->id >= 0 &&
                    std::none_of(downloadedQuestions.begin(), downloadedQuestions.end(),
                                 [](const auto& q) { return q.id == selectedQuestion->id; }))
                    selectedQuestion.reset();
            }
            world->updateWorld(land, plants, paths);
            world->updateHUD(population, balance, questionIDs, resultIDs, capacity);
            world->updateFollowers(std::move(followers));
            world->tick(dt);
            world->resize(w, h);
            const auto& image = world->frame(selectedQuestion ? &*selectedQuestion : nullptr,
                                             selectedAnswer, followerSprites);
            // A JNI menu-open handler can compose before nativeDraw.
            // Compare against the actually uploaded revision, not the last frame() call.
            const auto revision = world->frameRevision();
            presenter.present(image, w, h, revision != presentedRevision);
            presentedRevision = revision;
        } else {
            presenter.present(startup->frame(), w, h);
            presentedRevision = 0;
        }
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_ERROR, "IOracle", "Frame: %s", e.what());
        // Do not permanently kill the renderer for a single malformed panel.
        selectedQuestion.reset();
        selectedAnswer = -1;
        if (world)
            world->setPanelArt({});
    }
}

namespace {
    std::string fromJava(JNIEnv* env, jstring value) {
        if (!value)
            return {};
        auto raw = env->GetStringUTFChars(value, nullptr);
        if (!raw)
            return {};
        std::string result(raw);
        env->ReleaseStringUTFChars(value, raw);
        return result;
    }
    jobjectArray requestArray(JNIEnv* env, const game::HttpRequest& request) {
        auto array = env->NewObjectArray(2, env->FindClass("java/lang/String"), nullptr);
        if (!array)
            return nullptr;
        auto url = env->NewStringUTF(game::protocol::url(request).c_str());
        auto body = env->NewStringUTF(request.body.c_str());
        env->SetObjectArrayElement(array, 0, url);
        env->SetObjectArrayElement(array, 1, body);
        return array;
    }
} // namespace
extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeLoginRequest(JNIEnv* env, jclass,
                                                                 jstring device) {
    std::lock_guard<std::mutex> lock(networkMutex);
    try {
        return requestArray(env, preload.tryConnect("Oracle", fromJava(env, device)));
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_ERROR, "IOracle", "Login request: %s", e.what());
        return nullptr;
    }
}
extern "C" JNIEXPORT jint JNICALL Java_com_bigbluebubble_ioracle_OracleActivity_nativeLoginReply(
    JNIEnv* env, jclass, jboolean ok, jstring xml) {
    std::lock_guard<std::mutex> lock(networkMutex);
    try {
        preload.gotLogin(ok, fromJava(env, xml));
        if (preload.state() == game::PreloadingContext::State::Ready) {
            if (preload.serverTime() <= 0 ||
                preload.serverTime() > std::numeric_limits<int>::max()) {
                __android_log_print(ANDROID_LOG_WARN, "IOracle", "Invalid server login timestamp");
                return 0;
            }
            gameWorld.toolBox().calibrateTime(static_cast<int>(preload.serverTime()));
        }
        using State = game::PreloadingContext::State;
        return preload.state() == State::Ready            ? 1
               : preload.state() == State::UpdateRequired ? 2
                                                          : 0;
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_ERROR, "IOracle", "Login reply: %s", e.what());
        return 0;
    }
}
extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeQuestionsRequest(JNIEnv* env, jclass) {
    return requestArray(env, game::protocol::questions());
}
extern "C" JNIEXPORT jint JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeQuestionsReply(JNIEnv* env, jclass,
                                                                   jbyteArray xml) {
    std::lock_guard<std::mutex> lock(networkMutex);
    try {
        if (!xml)
            return -1;
        const auto size = env->GetArrayLength(xml);
        std::string text(size, '\0');
        if (size)
            env->GetByteArrayRegion(xml, 0, size, reinterpret_cast<jbyte*>(text.data()));
        if (env->ExceptionCheck())
            return -1;
        auto questions = game::XMLToSQL::insertNewQuestions(text);
        const auto now = gameWorld.toolBox().getServerTime();
        std::set<int> seen;
        questions.erase(std::remove_if(questions.begin(), questions.end(),
                                       [&](const auto& q) {
                                           if (q.id < 0 || q.category < 0 || q.category > 5 ||
                                               q.expires <= now || q.text.empty() ||
                                               q.answers.size() < 2 || q.answers.size() > 4)
                                               return true;
                                           std::set<int> ids;
                                           for (const auto& answer : q.answers)
                                               if (answer.id < 0 || answer.text.empty() ||
                                                   !ids.insert(answer.id).second)
                                                   return true;
                                           return !seen.insert(q.id).second;
                                       }),
                        questions.end());
        game::ActiveQuestionList next;
        for (const auto& q : questions)
            next.pushNewQuestion(
                q.id, float(double(q.expires) - double(gameWorld.toolBox().getServerTime())));
        activeQuestions = std::move(next);
        lastQuestionTick = gameWorld.toolBox().getServerTime();
        downloadedQuestions = questions;
        // Replace only the question queue; preserve other persistent world state.
        while (gameWorld.persistentData().questionSize() > 0)
            gameWorld.persistentData().popQuestionID();
        for (const auto& q : questions)
            if (q.expires > gameWorld.toolBox().getServerTime())
                gameWorld.persistentData().pushQuestion(q.id);
        gameWorld.checkForNewQuestions();
        __android_log_print(ANDROID_LOG_INFO, "IOracle", "Usable active server questions: %zu",
                            questions.size());
        return static_cast<jint>(questions.size());
    } catch (const std::exception&) {
        return -1;
    }
}

extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeStoreRequest(JNIEnv* env, jclass) {
    return requestArray(env, game::protocol::storeDef());
}
extern "C" JNIEXPORT jboolean JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeStoreReply(JNIEnv* env, jclass,
                                                               jbyteArray data) {
    if (!data)
        return JNI_FALSE;
    auto size = env->GetArrayLength(data);
    if (size <= 0 || size > 4 * 1024 * 1024)
        return JNI_FALSE;
    try {
        std::vector<std::uint8_t> bytes(size);
        env->GetByteArrayRegion(data, 0, size, reinterpret_cast<jbyte*>(bytes.data()));
        if (env->ExceptionCheck())
            return JNI_FALSE;
        auto next = sys::store::StoreData::parse(bytes);
        if (next.itemGroup.empty() || next.currency.empty())
            return JNI_FALSE;
        std::lock_guard<std::mutex> lock(catalogMutex);
        catalog = std::move(next);
        downloadedCatalog = true;
        return JNI_TRUE;
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_WARN, "IOracle", "Store response: %s", e.what());
        return JNI_FALSE;
    }
}

namespace {
    jstring utf8(JNIEnv* env, const std::string& value) {
        auto bytes = env->NewByteArray(static_cast<jsize>(value.size()));
        if (!bytes)
            return nullptr;
        env->SetByteArrayRegion(bytes, 0, static_cast<jsize>(value.size()),
                                reinterpret_cast<const jbyte*>(value.data()));
        auto cls = env->FindClass("java/lang/String");
        auto constructor = env->GetMethodID(cls, "<init>", "([BLjava/lang/String;)V");
        auto encoding = env->NewStringUTF("UTF-8");
        auto result = static_cast<jstring>(env->NewObject(cls, constructor, bytes, encoding));
        env->DeleteLocalRef(bytes);
        env->DeleteLocalRef(cls);
        env->DeleteLocalRef(encoding);
        return result;
    }
    jobjectArray stringRow(JNIEnv* env, const std::vector<std::string>& fields) {
        auto cls = env->FindClass("java/lang/String");
        auto row = env->NewObjectArray(static_cast<jsize>(fields.size()), cls, nullptr);
        env->DeleteLocalRef(cls);
        if (!row)
            return nullptr;
        for (size_t i = 0; i < fields.size(); ++i) {
            auto text = utf8(env, fields[i]);
            if (env->ExceptionCheck())
                return nullptr;
            env->SetObjectArrayElement(row, static_cast<jsize>(i), text);
            env->DeleteLocalRef(text);
        }
        return row;
    }
    jobjectArray rows(JNIEnv* env, const std::vector<std::vector<std::string>>& values) {
        auto cls = env->FindClass("[Ljava/lang/String;");
        auto result = env->NewObjectArray(static_cast<jsize>(values.size()), cls, nullptr);
        env->DeleteLocalRef(cls);
        if (!result)
            return nullptr;
        for (size_t i = 0; i < values.size(); ++i) {
            auto row = stringRow(env, values[i]);
            if (env->ExceptionCheck())
                return nullptr;
            env->SetObjectArrayElement(result, static_cast<jsize>(i), row);
            env->DeleteLocalRef(row);
        }
        return result;
    }
} // namespace
extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeQuestionRows(JNIEnv* env, jclass) {
    std::lock_guard<std::mutex> lock(networkMutex);
    std::vector<std::vector<std::string>> result;
    const auto now = gameWorld.toolBox().getServerTime();
    for (const auto& q : downloadedQuestions) {
        if (q.expires <= now || q.answers.empty())
            continue;
        std::vector<std::string> row = {std::to_string(q.id), q.text, std::to_string(q.expires),
                                        std::to_string(q.category), std::to_string(q.type)};
        for (const auto& a : q.answers) {
            row.push_back(std::to_string(a.id));
            row.push_back(a.text);
        }
        result.push_back(std::move(row));
    }
    return rows(env, result);
}
extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativePredictionRequest(JNIEnv* env, jclass,
                                                                      jint question, jint answer,
                                                                      jstring device, jint survey,
                                                                      jboolean retry) {
    std::lock_guard<std::mutex> lock(networkMutex);
    if (question < 0 || answer < 0 || (survey != 0 && survey != 1))
        return nullptr;
    if (retry) {
        // Only used for the locally validated durable submission journal.
        // Server validates new votes and allows exact accepted retries.
        return requestArray(
            env, game::protocol::prediction(answer, question, fromJava(env, device), survey));
    }
    for (const auto& q : downloadedQuestions)
        if (q.id == question && q.expires > gameWorld.toolBox().getServerTime())
            for (const auto& a : q.answers)
                if (a.id == answer && (survey == 0 || (survey == 1 && q.type == 1)))
                    return requestArray(env, game::protocol::prediction(
                                                 answer, question, fromJava(env, device), survey));
    return nullptr;
}
extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeAnswersRequest(JNIEnv* env, jclass,
                                                                   jintArray questions) {
    if (!questions)
        return nullptr;
    const auto count = env->GetArrayLength(questions);
    std::vector<jint> values(count);
    if (count)
        env->GetIntArrayRegion(questions, 0, count, values.data());
    return requestArray(env,
                        game::protocol::answers(std::vector<int>(values.begin(), values.end())));
}
extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeAnswerRows(JNIEnv* env, jclass,
                                                               jbyteArray xml) {
    if (!xml)
        return nullptr;
    try {
        const auto size = env->GetArrayLength(xml);
        std::string text(size, '\0');
        if (size)
            env->GetByteArrayRegion(xml, 0, size, reinterpret_cast<jbyte*>(text.data()));
        if (env->ExceptionCheck())
            return nullptr;
        auto answers = game::XMLToSQL::insertNewAnswers(text);
        std::vector<std::vector<std::string>> result;
        for (const auto& a : answers)
            result.push_back({std::to_string(a.questionId), std::to_string(a.answerId),
                              std::to_string(a.activationDate), a.source});
        return rows(env, result);
    } catch (const std::exception&) {
        return nullptr;
    }
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeShowQuestion(JNIEnv*, jclass, jint id,
                                                                 jint answer) {
    if (!world || !worldReady.load())
        return JNI_FALSE;
    world->setPanelArt({});
    if (id == 0) {
        std::lock_guard<std::mutex> lock(networkMutex);
        closeLuaQuestion();
        gameWorld.objects().endFollowerStory();
        selectedQuestion.reset();
        selectedAnswer = -1;
        world->dismissPanel();
        return JNI_TRUE;
    }
    std::lock_guard<std::mutex> lock(networkMutex);
    for (const auto& q : downloadedQuestions) {
        if (q.id != id || q.expires <= gameWorld.toolBox().getServerTime())
            continue;
        try {
            if (answer >= 0 && std::none_of(q.answers.begin(), q.answers.end(),
                                            [&](const auto& a) { return a.id == answer; }))
                return JNI_FALSE;
            world->dismissPanel();
            world->frame(&q, answer);
            selectedAnswer = answer;
            selectedQuestion = q;
            return JNI_TRUE;
        } catch (const std::exception& e) {
            __android_log_print(ANDROID_LOG_WARN, "IOracle", "Question menu: %s", e.what());
            selectedQuestion.reset();
            return JNI_FALSE;
        }
    }
    return JNI_FALSE;
}
extern "C" JNIEXPORT jint JNICALL Java_com_bigbluebubble_ioracle_OracleActivity_nativeMenuTouch(
    JNIEnv*, jclass, jfloat x, jfloat y, jint phase, jint width, jint height, jboolean placing) {
    if (!world || !worldReady.load() || !startup ||
        startup->phase() != iOracleStartup::Phase::Ready)
        return -1;
    try {
        int action = world->touch(x, y, phase, width, height, placing);
        if (phase == 1 && world->mainMenuActive() && action >= 100) {
            std::lock_guard<std::mutex> lock(networkMutex);
            if (originalLua) {
                try {
                    if (auto original = originalLua->mainMenuCommand(action))
                        action = *original;
                } catch (const std::exception& e) {
                    __android_log_print(ANDROID_LOG_WARN, "IOracle", "Main menu callback: %s",
                                        e.what());
                }
            }
            stopMainMenuBounce();
        }
        if (phase == 1 &&
            ((action <= -4000 && action >= -4011) || (action <= -5000 && action >= -5011))) {
            std::lock_guard<std::mutex> lock(networkMutex);
            if (originalLua && liveLuaEnabled) {
                const bool answer = action <= -5000;
                int qid =
                    answer ? world->resultAt(-5000 - action) : world->questionAt(-4000 - action);
                auto* p = gameWorld.objects().findPersonByQID(qid);
                if (p && !p->deleted()) {
                    try {
                        closeLuaQuestion();
                        auto id = p->visual().runtimeID;
                        auto route = originalLua->questionTouch(id, displayedRubies,
                                                                gameWorld.getQuestionCost(), false);
                        if (route) {
                            if (*route == 1 || *route == 4)
                                luaTouchedQuestion = id;
                            // Respect a pending animation's ignored-touch result.
                            if (*route == 0)
                                return -1;
                        }
                    } catch (const std::exception& e) {
                        __android_log_print(ANDROID_LOG_WARN, "IOracle", "Question touch Lua: %s",
                                            e.what());
                    }
                }
            }
        }
        if (action == -2 || action == 137) {
            std::lock_guard<std::mutex> lock(networkMutex);
            gameWorld.objects().endFollowerStory();
            closeLuaQuestion();
            if (action == -2) {
                selectedQuestion.reset();
                world->dismissPanel();
            }
        }
        return action;
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_WARN, "IOracle", "Touch: %s", e.what());
        return -1;
    }
}

extern "C" JNIEXPORT jlong JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeRestorePopulation(JNIEnv* env, jclass,
                                                                      jintArray history) {
    if (!history)
        return -1;
    try {
        const auto size = env->GetArrayLength(history);
        if (size % 4 || size > 400000)
            return -1;
        std::vector<jint> values(size);
        if (size)
            env->GetIntArrayRegion(history, 0, size, values.data());
        if (env->ExceptionCheck())
            return -1;
        std::vector<std::array<int, 4>> records;
        records.reserve(size / 4);
        for (int i = 0; i < size; i += 4)
            records.push_back({values[i], values[i + 1], values[i + 2], values[i + 3]});
        std::lock_guard<std::mutex> lock(networkMutex);
        if (!populationLoaded && !populationPath.empty()) {
            if (std::filesystem::exists(populationPath)) {
                if (std::filesystem::file_size(populationPath) > 16 * 1024 * 1024)
                    throw std::runtime_error("Population save too large");
                std::ifstream in(populationPath, std::ios::binary);
                if (!in)
                    throw std::runtime_error("Cannot read population save");
                std::string snapshot((std::istreambuf_iterator<char>(in)), {});
                gameWorld.loadPopulation(snapshot);
            }
        }
        gameWorld.restorePredictions(records, true);
        populationLoaded = true;
        trySavePopulation();
        predictedIDs.clear();
        for (const auto& row : records)
            predictedIDs.insert(row[0]);
        return static_cast<jlong>(gameWorld.objects().population());
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_WARN, "IOracle", "Population restore: %s", e.what());
        return -1;
    }
}

extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeAuxRequest(JNIEnv* env, jclass, jint kind,
                                                               jstring device,
                                                               jobjectArray fields) {
    try {
        auto id = fromJava(env, device);
        switch (kind) {
        case 0:
            return requestArray(env, game::protocol::settings());
        case 1:
            return requestArray(env, game::protocol::plantInfo());
        case 7:
        case 30:
            return requestArray(env, game::protocol::highScore(id, kind));
        case 2:
            return requestArray(env, game::protocol::rewards(id));
        case 40:
        case 41:
        case 42: {
            if (!fields || env->GetArrayLength(fields) != 1)
                return nullptr;
            auto value = static_cast<jstring>(env->GetObjectArrayElement(fields, 0));
            auto qid = std::stoi(fromJava(env, value));
            env->DeleteLocalRef(value);
            if (qid < 0)
                return nullptr;
            return requestArray(env, kind == 42 ? game::protocol::surveyResults(qid)
                                                : game::protocol::questionResults(qid, kind == 41));
        }
        case 3: {
            if (!fields || env->GetArrayLength(fields) != 5)
                return nullptr;
            std::array<std::string, 5> form;
            for (int i = 0; i < 5; ++i) {
                auto value = static_cast<jstring>(env->GetObjectArrayElement(fields, i));
                form[i] = fromJava(env, value);
                env->DeleteLocalRef(value);
            }
            return requestArray(
                env, game::protocol::userQuestion(form[0], {form[1], form[2], form[3], form[4]}));
        }
        default:
            return nullptr;
        }
    } catch (const std::exception&) {
        return nullptr;
    }
}
extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeAuxReply(JNIEnv* env, jclass, jint kind,
                                                             jbyteArray xml) {
    if (!xml)
        return nullptr;
    try {
        auto size = env->GetArrayLength(xml);
        std::string text(size, '\0');
        if (size)
            env->GetByteArrayRegion(xml, 0, size, reinterpret_cast<jbyte*>(text.data()));
        if (env->ExceptionCheck())
            return nullptr;
        std::vector<std::vector<std::string>> result;
        std::lock_guard<std::mutex> lock(networkMutex);
        auto& data = gameWorld.persistentData();
        switch (kind) {
        case 0: {
            auto settings = game::parseSettings(text);
            if (auto it = settings.find("QuestionCost");
                it != settings.end() && it->second >= 0 && double(it->second) <= 2147483647.0)
                gameWorld.setQuestionCost(static_cast<int>(it->second));
            game::XMLToSQL::adjustSettings(text, data);
            settingsLoaded = true;
            if (auto it = settings.find("LoveFactorDenom"); it != settings.end())
                gameWorld.objects().loveFactorDenom = it->second;
            if (auto it = settings.find("PercentSpawnCap"); it != settings.end())
                gameWorld.objects().percentSpawnCap = it->second;
            break;
        }
        case 1:
            game::XMLToSQL::adjustPlantInfo(text, data);
            plantsLoaded = true;
            break;
        case 7:
        case 30: {
            std::vector<std::pair<std::string, int>> scores;
            int rank = 0;
            gameWorld.readHighScore(text, scores, rank);
            result.push_back({std::to_string(rank)});
            for (const auto& entry : scores)
                result.push_back({entry.first, std::to_string(entry.second)});
            break;
        }
        case 40:
        case 41:
            for (auto entry : game::parseLifeline(text)) {
                if (entry.answerID < 0 || entry.count < 0)
                    throw std::runtime_error("Invalid lifeline count");
                result.push_back({std::to_string(entry.answerID), std::to_string(entry.count)});
            }
            break;
        case 42:
            for (auto [id, count] : game::parseSurvey(text)) {
                if (id < 0 || count < 0)
                    throw std::runtime_error("Invalid survey count");
                result.push_back({std::to_string(id), std::to_string(count)});
            }
            break;
        case 2:
            for (const auto& reward : game::parseRewards(text)) {
                if (reward.amount < 0)
                    throw std::runtime_error("Invalid ruby reward");
                result.push_back({std::to_string(reward.amount), reward.message});
            }
            break;
        default:
            return nullptr;
        }
        return rows(env, result);
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_WARN, "IOracle", "Server response: %s", e.what());
        return nullptr;
    }
}

extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativePlantCatalog(JNIEnv* env, jclass) {
    std::lock_guard<std::mutex> c(catalogMutex);
    std::lock_guard<std::mutex> n(networkMutex);
    std::vector<std::vector<std::string>> result;
    const auto* group = catalog.GetGroup("buildings");
    if (group)
        for (const auto& item : group->item) {
            if (item.id < 0 || item.id >= 12 || item.price < 0)
                continue;
            auto info = gameWorld.persistentData().getPlantStoreInfo(item.id);
            if (info.rt <= 0)
                continue;
            result.push_back({std::to_string(item.id), std::to_string(item.price),
                              std::to_string(info.pop), std::to_string(info.rr),
                              std::to_string(info.rt), std::to_string(info.l)});
        }
    return rows(env, result);
}
extern "C" JNIEXPORT jboolean JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeRestorePlants(JNIEnv* env, jclass,
                                                                  jlongArray raw, jstring terrain) {
    if (!raw)
        return JNI_FALSE;
    try {
        const auto count = env->GetArrayLength(raw);
        if (count < 1 || (count - 1) % 6 || count > 385)
            return JNI_FALSE;
        std::vector<jlong> v(count);
        env->GetLongArrayRegion(raw, 0, count, v.data());
        if (env->ExceptionCheck() || v[0] < 0 || v[0] > INT32_MAX)
            return JNI_FALSE;
        std::vector<PersistentData::PlantState> states;
        for (int i = 1; i < count; i += 6) {
            if (v[i] < 0 || v[i] >= 12 || v[i + 1] < 0 || v[i + 1] >= 32 || v[i + 2] < 0 ||
                v[i + 2] >= 32 || v[i + 3] < 0 || v[i + 3] > INT32_MAX ||
                (v[i + 4] != 0 && v[i + 4] != 1) || (v[i + 5] != 1 && v[i + 5] != 2))
                return JNI_FALSE;
            states.push_back({int(v[i]), int(v[i + 1]), int(v[i + 2]), v[i + 3], bool(v[i + 4]),
                              127, int(v[i + 5])});
        }
        std::lock_guard<std::mutex> lock(networkMutex);
        gameWorld.restorePlants(states, int(v[0]), fromJava(env, terrain));
        displayedRubies = int(v[0]);
        return JNI_TRUE;
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_WARN, "IOracle", "Plant restore: %s", e.what());
        return JNI_FALSE;
    }
}
extern "C" JNIEXPORT jlongArray JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativePlantAction(JNIEnv* env, jclass, jint type,
                                                                jint x, jint y, jlong balance) {
    try {
        if (balance < 0 || balance > INT32_MAX)
            return nullptr;
        std::lock_guard<std::mutex> c(catalogMutex);
        std::lock_guard<std::mutex> n(networkMutex);
        auto& data = gameWorld.persistentData();
        data.setRubies(int(balance));
        if (type >= 0) {
            if (type >= 12)
                return nullptr;
            auto* item = catalog.GetItem("building" + std::to_string(type + 1));
            if (!item || item->id != type || item->price < 0 ||
                !gameWorld.addTemporaryPlant(type, x, y))
                return nullptr;
            if (!gameWorld.acceptPlant(item->price)) {
                gameWorld.cancelPlant();
                return nullptr;
            }
        } else if (type == -1) {
            const auto& plants = gameWorld.objects().plants();
            if (x < 0 || size_t(x) >= plants.size())
                return nullptr;
            // Do not consume a saved visible ruby before the plant catalog arrives.
            if (data.getPlantStoreInfo(plants[x]->state().type).rt <= 0)
                return nullptr;
            gameWorld.tickPlants(0);
            if (!plants[x]->ruby().enabled())
                return nullptr;
            plants[x]->ruby().touchDown();
        } else if (type != -2)
            return nullptr;
        gameWorld.saveState();
        displayedRubies = data.rubies();
        std::vector<jlong> result{data.rubies()};
        for (const auto& p : data.plants) {
            result.insert(result.end(),
                          {p.type, p.x, p.y, p.nextRuby, p.rubyVisible ? 1 : 0, p.footprint});
        }
        auto array = env->NewLongArray(static_cast<jsize>(result.size()));
        if (array)
            env->SetLongArrayRegion(array, 0, static_cast<jsize>(result.size()), result.data());
        return array;
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_WARN, "IOracle", "Plant action: %s", e.what());
        return nullptr;
    }
}

extern "C" JNIEXPORT jint JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeQuestionAt(JNIEnv*, jclass, jint index) {
    try {
        return world ? world->questionAt(static_cast<size_t>(index)) : -1;
    } catch (...) {
        return -1;
    }
}
extern "C" JNIEXPORT void JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeRubyBalance(JNIEnv*, jclass, jlong amount) {
    if (amount < 0 || amount > INT32_MAX)
        return;
    std::lock_guard<std::mutex> lock(networkMutex);
    displayedRubies = int(amount);
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_bigbluebubble_ioracle_OracleActivity_nativeShowPanel(
    JNIEnv* env, jclass, jstring title, jobjectArray labels, jintArray ids, jstring art) {
    if (!world || !labels || !ids)
        return JNI_FALSE;
    try {
        const auto count = env->GetArrayLength(ids);
        const auto requestedArt = fromJava(env, art);
        if (count < 1 ||
            count > (requestedArt == "store"      ? 10
                     : requestedArt == "mainmenu" ? 5
                                                  : 4) ||
            env->GetArrayLength(labels) != count)
            return JNI_FALSE;
        std::vector<jint> values(count);
        env->GetIntArrayRegion(ids, 0, count, values.data());
        game::Question panel;
        panel.id = --panelSerial;
        panel.text = fromJava(env, title);
        for (int i = 0; i < count; ++i) {
            auto label = static_cast<jstring>(env->GetObjectArrayElement(labels, i));
            panel.answers.push_back({values[i], fromJava(env, label)});
            env->DeleteLocalRef(label);
        }
        if (env->ExceptionCheck())
            return JNI_FALSE;
        auto artwork = fromJava(env, art);
        bool plantArt = false;
        for (int type = 0; type < 12; ++type)
            if (artwork == "plantstat:" + std::to_string(type))
                plantArt = true;
        if (artwork != "gfx/menus/title" && artwork != "gfx/menus/help_screen_01" &&
            artwork != "gfx/menus/help_screen_03" && artwork != "store" && artwork != "story" &&
            artwork != "mainmenu" && !plantArt)
            artwork.clear();
        if (artwork != "story") {
            std::lock_guard<std::mutex> lock(networkMutex);
            gameWorld.objects().endFollowerStory();
        }
        const bool mainMenu = artwork == "mainmenu";
        world->setPanelArt(std::move(artwork));
        {
            std::lock_guard<std::mutex> lock(networkMutex);
            stopMainMenuBounce();
            if (mainMenu && originalLua) {
                try {
                    mainMenuBouncing = originalLua->bounceInit(mainMenuBounceID);
                    if (mainMenuBouncing)
                        world->setMainMenuScale(0);
                } catch (const std::exception& e) {
                    __android_log_print(ANDROID_LOG_WARN, "IOracle", "Main menu init Lua: %s",
                                        e.what());
                }
            }
        }
        world->frame(&panel);
        selectedQuestion = std::move(panel);
        selectedAnswer = -1;
        return JNI_TRUE;
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_WARN, "IOracle", "Panel: %s", e.what());
        return JNI_FALSE;
    }
}

extern "C" JNIEXPORT void JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeCameraZoom(JNIEnv*, jclass, jfloat factor) {
    if (world && worldReady.load())
        world->zoom(factor);
}

extern "C" JNIEXPORT jint JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeResultAt(JNIEnv*, jclass, jint index) {
    try {
        return world ? world->resultAt(static_cast<size_t>(index)) : -1;
    } catch (...) {
        return -1;
    }
}
extern "C" JNIEXPORT void JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeResolveAnimation(JNIEnv*, jclass, jint id,
                                                                     jboolean correct) {
    if (world)
        world->resolveAnimation(id, correct);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeIsReady(JNIEnv*, jclass) {
    return world && worldReady.load() && startup && startup->phase() == iOracleStartup::Phase::Ready
               ? JNI_TRUE
               : JNI_FALSE;
}

extern "C" JNIEXPORT jint JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeBeginWorld(JNIEnv*, jclass, jint gate) {
    std::lock_guard<std::mutex> lock(networkMutex);
    if (preload.state() != game::PreloadingContext::State::Ready)
        return -1;
    try {
        std::vector<std::pair<int, int>> active;
        const auto now = gameWorld.toolBox().getServerTime();
        for (const auto& q : downloadedQuestions) {
            if (q.expires > now && !predictedIDs.count(q.id))
                active.emplace_back(q.id, q.category);
            if (active.size() == 12)
                break;
        }
        gameWorld.syncQuestioners(active);
        if (gate == 1) {
            // The original tutorial script requests stopSpawning. Execute the
            // recovered callback when available, preserving the online gate.
            try {
                if (originalLua && originalLua->tutorialStop())
                    __android_log_print(ANDROID_LOG_INFO, "IOracle", "Original Lua tutorial stop");
            } catch (const std::exception& e) {
                __android_log_print(ANDROID_LOG_WARN, "IOracle", "Tutorial Lua: %s", e.what());
            }
            gameWorld.stopSpawning();
        } else {
            gameWorld.startSpawning(gate == 2);
            gameWorld.tick(0);
        }
        worldReady.store(true);
        __android_log_print(ANDROID_LOG_INFO, "IOracle",
                            "World entry: eligible=%zu waiting=%d gate=%d", active.size(),
                            gameWorld.questionWaiting(), gate);
        return static_cast<jint>(active.size());
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_ERROR, "IOracle", "World entry: %s", e.what());
        return -1;
    }
}
extern "C" JNIEXPORT void JNICALL Java_com_bigbluebubble_ioracle_OracleActivity_nativeStartSpawning(
    JNIEnv*, jclass, jboolean firstOnly) {
    std::lock_guard<std::mutex> lock(networkMutex);
    try {
        if (firstOnly) {
            try {
                if (originalLua && originalLua->tutorialStart())
                    __android_log_print(ANDROID_LOG_INFO, "IOracle", "Original Lua tutorial start");
            } catch (const std::exception& e) {
                __android_log_print(ANDROID_LOG_WARN, "IOracle", "Tutorial Lua: %s", e.what());
            }
        }
        gameWorld.startSpawning(firstOnly);
        gameWorld.tick(0);
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_ERROR, "IOracle", "Start spawning: %s", e.what());
    }
}
extern "C" JNIEXPORT jboolean JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeFirstQuestionVisible(JNIEnv*, jclass) {
    return world && !selectedQuestion && world->firstQuestionVisible() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeShowSurveyPrediction(JNIEnv*, jclass, jint id) {
    if (!world || !worldReady.load())
        return JNI_FALSE;
    std::lock_guard<std::mutex> lock(networkMutex);
    try {
        for (const auto& q : downloadedQuestions) {
            if (q.id != id || q.type != 1 || q.expires <= gameWorld.toolBox().getServerTime())
                continue;
            auto question = q;
            question.text = "What will be the most popular answer?";
            world->dismissPanel();
            world->setLifelines(2);
            world->frame(&question, -1);
            selectedQuestion = std::move(question);
            selectedAnswer = -1;
            return JNI_TRUE;
        }
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_WARN, "IOracle", "Survey panel: %s", e.what());
    }
    return JNI_FALSE;
}

extern "C" JNIEXPORT jint JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeQuestionCost(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(networkMutex);
    return gameWorld.getQuestionCost();
}
extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeFollowerStory(JNIEnv* env, jclass) {
    if (!world || !world->selectedStory())
        return nullptr;
    const auto& p = *world->selectedStory();
    bool coupled = p.coupled;
    if (p.question >= 0) {
        std::lock_guard<std::mutex> lock(networkMutex);
        if (originalLua && liveLuaEnabled) {
            try {
                closeLuaQuestion();
                if (auto route = originalLua->questionTouch(p.runtimeID, displayedRubies,
                                                            gameWorld.getQuestionCost()))
                    if (*route == 3)
                        luaTouchedQuestion = p.runtimeID;
            } catch (const std::exception& e) {
                __android_log_print(ANDROID_LOG_WARN, "IOracle", "Question story Lua: %s",
                                    e.what());
            }
        }
    }
    if (p.question < 0) {
        std::lock_guard<std::mutex> lock(networkMutex);
        try {
            if (originalLua) {
                auto original = liveLuaEnabled
                                    ? originalLua->liveFollowerStory(p.runtimeID, coupled)
                                    : std::nullopt;
                if (!original)
                    original = originalLua->followerStory(coupled);
                if (original) {
                    coupled = *original;
                    gameWorld.objects().beginFollowerStory(p.runtimeID);
                }
            }
        } catch (const std::exception& e) {
            __android_log_print(ANDROID_LOG_WARN, "IOracle", "Follower Lua: %s", e.what());
        }
    }
    return rows(env, {{p.name, p.partner, std::to_string(p.birth), std::to_string(p.category),
                       std::to_string(p.denomination), coupled ? "1" : "0",
                       std::to_string(p.question), std::to_string(p.anniversary)}});
}

extern "C" JNIEXPORT void JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativePopulationPath(JNIEnv* env, jclass,
                                                                   jstring path) {
    std::lock_guard<std::mutex> lock(networkMutex);
    auto next = std::filesystem::path(fromJava(env, path));
    if (next != populationPath) {
        populationPath = std::move(next);
        populationLoaded = false;
    }
}
extern "C" JNIEXPORT void JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeSavePopulation(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(networkMutex);
    trySavePopulation();
}

extern "C" JNIEXPORT void JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeEditorMode(JNIEnv*, jclass, jint mode) {
    if (world) {
        std::lock_guard<std::mutex> lock(networkMutex);
        selectedQuestion.reset();
        selectedAnswer = -1;
        int command = mode;
        try {
            if (originalLua)
                if (auto recovered = originalLua->editorCommand(mode))
                    command = *recovered;
        } catch (const std::exception& e) {
            __android_log_print(ANDROID_LOG_WARN, "IOracle", "Editor Lua: %s", e.what());
        }
        world->setEditor(command);
    }
}
extern "C" JNIEXPORT jstring JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeTerrainState(JNIEnv* env, jclass) {
    std::lock_guard<std::mutex> lock(networkMutex);
    try {
        return env->NewStringUTF(gameWorld.objects().saveTerrain().c_str());
    } catch (const std::exception&) {
        return nullptr;
    }
}
extern "C" JNIEXPORT jboolean JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeRestoreTerrain(JNIEnv* env, jclass,
                                                                   jstring state) {
    std::lock_guard<std::mutex> lock(networkMutex);
    try {
        return gameWorld.objects().restoreTerrain(fromJava(env, state)) ? JNI_TRUE : JNI_FALSE;
    } catch (const std::exception&) {
        return JNI_FALSE;
    }
}
extern "C" JNIEXPORT jstring JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeEditTerrain(JNIEnv* env, jclass, jint cell) {
    if (!world || cell < 0 || cell >= 1024 || world->editorMode() < 1)
        return nullptr;
    std::lock_guard<std::mutex> lock(networkMutex);
    try {
        if (!gameWorld.objects().editTerrain(world->editorMode(), cell / 32, cell % 32))
            return nullptr;
        return env->NewStringUTF(gameWorld.objects().saveTerrain().c_str());
    } catch (const std::exception&) {
        return nullptr;
    }
}
extern "C" JNIEXPORT void JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeSetPlacement(JNIEnv*, jclass, jint type) {
    if (world)
        world->setPlacement(type);
}

extern "C" JNIEXPORT jint JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeLifelinePrice(JNIEnv*, jclass, jint id) {
    std::lock_guard<std::mutex> lock(catalogMutex);
    const auto* group = catalog.GetGroup("lifeline");
    // All four original records have item.id=0; Lua indexes the group.
    if (group && id >= 0 && size_t(id) < group->item.size() && group->item[id].price >= 0)
        return group->item[id].price;
    return -1;
}
extern "C" JNIEXPORT jboolean JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeShowHintQuestion(JNIEnv* env, jclass, jint qid,
                                                                     jboolean survey,
                                                                     jobjectArray labels) {
    if (!world || !labels)
        return JNI_FALSE;
    std::lock_guard<std::mutex> lock(networkMutex);
    try {
        for (const auto& q : downloadedQuestions) {
            if (q.id != qid || q.expires <= gameWorld.toolBox().getServerTime() ||
                q.answers.size() != size_t(env->GetArrayLength(labels)))
                continue;
            auto next = q;
            if (survey)
                next.text = "What will be the most popular answer?";
            for (size_t i = 0; i < next.answers.size(); ++i) {
                auto value =
                    static_cast<jstring>(env->GetObjectArrayElement(labels, static_cast<jsize>(i)));
                next.answers[i].text = fromJava(env, value);
                env->DeleteLocalRef(value);
            }
            world->dismissPanel();
            world->setLifelines(survey ? 2 : 0);
            world->frame(&next, -1);
            selectedQuestion = std::move(next);
            selectedAnswer = -1;
            return JNI_TRUE;
        }
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_WARN, "IOracle", "Hint: %s", e.what());
    }
    return JNI_FALSE;
}
extern "C" JNIEXPORT jboolean JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeShowSurveyChart(JNIEnv* env, jclass,
                                                                    jstring title,
                                                                    jobjectArray labels,
                                                                    jintArray percents) {
    if (!world || !labels || !percents)
        return JNI_FALSE;
    try {
        auto n = env->GetArrayLength(labels);
        if (n < 2 || n > 4 || env->GetArrayLength(percents) != n)
            return JNI_FALSE;
        std::vector<jint> values(n);
        env->GetIntArrayRegion(percents, 0, n, values.data());
        game::Question q;
        q.id = --panelSerial;
        q.text = fromJava(env, title);
        std::vector<std::pair<std::string, int>> bars;
        for (int i = 0; i < n; ++i) {
            if (values[i] < 0 || values[i] > 1000)
                return JNI_FALSE;
            auto value = static_cast<jstring>(env->GetObjectArrayElement(labels, i));
            bars.emplace_back(fromJava(env, value), values[i]);
            env->DeleteLocalRef(value);
        }
        q.answers.push_back({145, "Continue"});
        world->dismissPanel();
        world->setSurveyChart(std::move(bars));
        world->frame(&q);
        selectedQuestion = std::move(q);
        selectedAnswer = -1;
        return JNI_TRUE;
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_WARN, "IOracle", "Survey chart: %s", e.what());
        return JNI_FALSE;
    }
}

extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativePlantStats(JNIEnv* env, jclass, jint index) {
    std::lock_guard<std::mutex> lock(networkMutex);
    const auto& plants = gameWorld.objects().plants();
    if (index < 0 || size_t(index) >= plants.size())
        return nullptr;
    auto p = plants[index]->state();
    auto info = gameWorld.persistentData().getPlantStoreInfo(p.type);
    if (info.rt <= 0)
        return nullptr;
    auto remaining =
        p.rubyVisible ? 0
                      : std::max<std::int64_t>(0, p.nextRuby - gameWorld.toolBox().getLocalTime());
    return rows(env, {{std::to_string(p.type), std::to_string(remaining), std::to_string(info.rr),
                       std::to_string(info.rt), std::to_string(info.pop), std::to_string(info.l),
                       p.rubyVisible ? "1" : "0"}});
}
