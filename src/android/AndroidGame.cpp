#include "game/iOracleStartup.h"
#include "sys/android/Presenter.h"
#include "sys/File.h"
#include <android/log.h>
#include <jni.h>
#include <memory>

namespace {
    sys::android::Presenter presenter;
    std::unique_ptr<iOracleStartup> startup;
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
        startup = std::move(game);
        return nullptr;
    } catch (const std::exception& e) {
        __android_log_print(ANDROID_LOG_ERROR, "IOracle", "%s", e.what());
        return env->NewStringUTF(e.what());
    }
}

extern "C" JNIEXPORT void JNICALL
Java_com_bigbluebubble_ioracle_OracleActivity_nativeDraw(JNIEnv*, jclass, jint w, jint h) {
    if (startup) presenter.present(startup->splash(), w, h);
}
