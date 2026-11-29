#include "game/iOracleStartup.h"
#include "sys/android/Presenter.h"
#include "sys/File.h"
#include <android/log.h>
#include <jni.h>
#include <memory>
#include <chrono>
#include <algorithm>

namespace {
    sys::android::Presenter presenter;
    std::unique_ptr<iOracleStartup> startup;
    std::chrono::steady_clock::time_point previous;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeStart(JNIEnv* env, jclass, jstring root) {
    presenter.contextCreated();
    startup.reset();
    const char* raw = env->GetStringUTFChars(root, nullptr);
    if (!raw) return nullptr;
    std::string path(raw);
    env->ReleaseStringUTFChars(root, raw);
    try {
        auto game = std::make_unique<iOracleStartup>();
        sys::File::setSaveDir((std::filesystem::path(path).parent_path() / "save").string());
        game->load(path);
        for (const auto& path : game->missingImages())
            __android_log_print(ANDROID_LOG_WARN,"IOracle","Missing startup texture: %s",path.c_str());
        for (const auto& entry : game->menuErrors())
            __android_log_print(ANDROID_LOG_WARN,"IOracle","Menu %s: %s",entry.first.c_str(),entry.second.c_str());
        __android_log_print(ANDROID_LOG_INFO,"IOracle","Parsed %zu original menus",game->menus().size());
        startup = std::move(game);
        previous = std::chrono::steady_clock::now();
        return nullptr;
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_ERROR, "IOracle", "%s", e.what());
        return env->NewStringUTF(e.what());
    }
}

extern "C" JNIEXPORT void JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeDraw(JNIEnv*, jclass, jint w, jint h) {
    if (!startup) return;
    try {
        auto now = std::chrono::steady_clock::now();
        startup->tick(std::min(.1f,std::chrono::duration<float>(now-previous).count()));
        previous = now;
        presenter.present(startup->frame(), w, h);
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_ERROR,"IOracle","Frame: %s",e.what());
        startup.reset();
    }
}
