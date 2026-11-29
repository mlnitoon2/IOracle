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
#include <mutex>
#include <atomic>
#include "sys/store/StoreData.h"
#include "game/WorldPreview.h"

namespace {
    sys::android::Presenter presenter;
    std::unique_ptr<iOracleStartup> startup;
    std::chrono::steady_clock::time_point previous;
    std::unique_ptr<game::WorldPreview> world;
    std::atomic<bool> worldReady{false};
    std::mutex catalogMutex;
    sys::store::StoreData catalog;
    bool downloadedCatalog = false;
} // namespace

extern "C" JNIEXPORT jstring JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeStart(JNIEnv* env, jclass, jstring root) {
    presenter.contextCreated();
    startup.reset();
    world.reset();
    const char* raw = env->GetStringUTFChars(root, nullptr);
    if (!raw)
        return nullptr;
    std::string path(raw);
    env->ReleaseStringUTFChars(root, raw);
    try {
        auto game = std::make_unique<iOracleStartup>();
        sys::File::setSaveDir((std::filesystem::path(path).parent_path() / "save").string());
        game->load(path);
        {
            std::lock_guard<std::mutex> lock(catalogMutex);
            if (!downloadedCatalog)
                catalog = sys::store::StoreData::load(std::filesystem::path(path) /
                                                      "xml_bin/store_def.bin");
            __android_log_print(ANDROID_LOG_INFO, "IOracle", "Store groups: %zu",
                                catalog.itemGroup.size());
        }
        try {
            auto preview = std::make_unique<game::WorldPreview>();
            preview->load(path);
            world = std::move(preview);
        } catch (const std::exception& e) {
            __android_log_print(ANDROID_LOG_WARN, "IOracle", "World preview: %s", e.what());
        }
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
    if (!startup)
        return;
    try {
        auto now = std::chrono::steady_clock::now();
        float dt = std::min(.1f, std::chrono::duration<float>(now - previous).count());
        startup->tick(dt);
        previous = now;
        if (world && worldReady.load() && startup->phase() == iOracleStartup::Phase::Ready) {
            world->tick(dt);
            presenter.present(world->frame(), w, h);
        } else
            presenter.present(startup->frame(), w, h);
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_ERROR, "IOracle", "Frame: %s", e.what());
        startup.reset();
    }
}

namespace {
    std::mutex networkMutex;
    game::PreloadingContext preload;
    game::ActiveQuestionList activeQuestions;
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
    return requestArray(env, preload.tryConnect("Oracle", fromJava(env, device)));
}
extern "C" JNIEXPORT jint JNICALL Java_com_bigbluebubble_ioracle_OracleActivity_nativeLoginReply(
    JNIEnv* env, jclass, jboolean ok, jstring xml) {
    std::lock_guard<std::mutex> lock(networkMutex);
    preload.gotLogin(ok, fromJava(env, xml));
    using State = game::PreloadingContext::State;
    return preload.state() == State::Ready ? 1 : preload.state() == State::UpdateRequired ? 2 : 0;
}
extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeQuestionsRequest(JNIEnv* env, jclass) {
    return requestArray(env, game::protocol::questions());
}
extern "C" JNIEXPORT jint JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeQuestionsReply(JNIEnv* env, jclass,
                                                                   jstring xml) {
    std::lock_guard<std::mutex> lock(networkMutex);
    try {
        auto questions = game::XMLToSQL::insertNewQuestions(fromJava(env, xml));
        game::ActiveQuestionList next;
        for (const auto& q : questions)
            next.pushNewQuestion(q.id, float(double(q.expires) - double(preload.serverTime())));
        activeQuestions = std::move(next);
        worldReady.store(true);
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
