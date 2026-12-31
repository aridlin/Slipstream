#include <android_native_app_glue.h>

// Called from Rookfall's native event loop. Android resumes its original
// NativeActivity and EGL surface after the child SDL activity finishes.
extern "C" bool storyFlight(android_app *app, bool blackSun, bool preview) {
    if (!app || !app->activity || app->destroyRequested)
        return false;
    auto *activity = app->activity;
    auto *vm = activity->vm;
    JNIEnv *env = nullptr;
    bool attached = vm->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6) != JNI_OK;
    if (attached && vm->AttachCurrentThread(&env, nullptr) != JNI_OK)
        return false;

    jclass owner = env->GetObjectClass(activity->clazz);
    jmethodID start = owner ? env->GetMethodID(owner, "startFlight", "(ZZ)V") : nullptr;
    if (start)
        env->CallVoidMethod(activity->clazz, start, jboolean(blackSun), jboolean(preview));
    bool ok = start && !env->ExceptionCheck();
    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();
        env->ExceptionClear();
    }
    if (owner)
        env->DeleteLocalRef(owner);
    if (attached)
        vm->DetachCurrentThread();
    return ok;
}
