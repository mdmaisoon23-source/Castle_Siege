// Calling the Android activity from the game, for the two save-file actions that cannot be done
// from inside the app sandbox: writing a copy into the phone's Downloads folder, and reading one
// back through the system file picker. Everything else is plain files in the app's files dir.
#pragma once
#include <string>

#ifdef __ANDROID__
#include <SDL_system.h>
#include <jni.h>

namespace cs {
namespace android {

// Calls an activity method that returns a String; the string is shown to the player as a message.
inline std::string CallString(const char* method) {
    JNIEnv* env = (JNIEnv*)SDL_AndroidGetJNIEnv();
    jobject act = (jobject)SDL_AndroidGetActivity();
    if (!env || !act) return "Android bridge unavailable";
    std::string out = "Android bridge unavailable";
    jclass cls = env->GetObjectClass(act);
    jmethodID m = cls ? env->GetMethodID(cls, method, "()Ljava/lang/String;") : nullptr;
    if (m) {
        jstring r = (jstring)env->CallObjectMethod(act, m);
        if (env->ExceptionCheck()) { env->ExceptionClear(); out = "Android call failed"; }
        else if (r) {
            const char* c = env->GetStringUTFChars(r, nullptr);
            if (c) { out = c; env->ReleaseStringUTFChars(r, c); }
            env->DeleteLocalRef(r);
        }
    }
    if (cls) env->DeleteLocalRef(cls);
    env->DeleteLocalRef(act);
    return out;
}

// Opens the system file picker; the activity copies the chosen file over the save and restarts.
inline void ImportSave() {
    JNIEnv* env = (JNIEnv*)SDL_AndroidGetJNIEnv();
    jobject act = (jobject)SDL_AndroidGetActivity();
    if (!env || !act) return;
    jclass cls = env->GetObjectClass(act);
    jmethodID m = cls ? env->GetMethodID(cls, "importSave", "()V") : nullptr;
    if (m) env->CallVoidMethod(act, m);
    if (env->ExceptionCheck()) env->ExceptionClear();
    if (cls) env->DeleteLocalRef(cls);
    env->DeleteLocalRef(act);
}

}  // namespace android
}  // namespace cs
#endif
