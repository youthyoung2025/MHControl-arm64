#include <jni.h>
#include <stdint.h>
#include <string.h>

/* Minimal 64-bit implementation of the legacy Hikvision StreamConfig JNI.
   The original arm32 library parses the camera's ability XML and manages
   compression profiles. This implementation provides stable default stream
   capabilities sufficient for the preview path to proceed. */

#define MAX_HANDLES 128

static int handle_used[MAX_HANDLES];
static int handle_substream[MAX_HANDLES];
static int handle_last_error[MAX_HANDLES];
static volatile int table_lock = 0;

static void lock_table(void) {
    while (__sync_lock_test_and_set(&table_lock, 1)) { }
}
static void unlock_table(void) {
    __sync_lock_release(&table_lock);
}

static int handle_alloc(void) {
    lock_table();
    for (int i = 0; i < MAX_HANDLES; i++) {
        if (!handle_used[i]) {
            handle_used[i] = 1;
            handle_substream[i] = 1;
            handle_last_error[i] = 0;
            unlock_table();
            return i + 1;
        }
    }
    unlock_table();
    return 0;
}

static int valid_handle(jint h) {
    return h >= 1 && h <= MAX_HANDLES;
}

static jclass safe_find_class(JNIEnv *env, const char *name) {
    jclass c = (*env)->FindClass(env, name);
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        return NULL;
    }
    return c;
}

static jobjectArray make_resolution_array(JNIEnv *env, int stream_type) {
    jclass fr_cls = safe_find_class(env, "com/mobile/streamconfig/FrameRate");
    jclass br_cls = safe_find_class(env, "com/mobile/streamconfig/Bitrate");
    jclass res_cls = safe_find_class(env, "com/mobile/streamconfig/Resolution");
    if (!fr_cls || !br_cls || !res_cls) return NULL;

    jmethodID fr_ctor = (*env)->GetMethodID(env, fr_cls, "<init>", "(ILjava/lang/String;)V");
    jmethodID br_ctor = (*env)->GetMethodID(env, br_cls, "<init>", "(IILjava/lang/String;)V");
    jmethodID res_ctor = (*env)->GetMethodID(env, res_cls, "<init>",
        "(ILjava/lang/String;[Lcom/mobile/streamconfig/FrameRate;[Lcom/mobile/streamconfig/Bitrate;II)V");
    if (!fr_ctor || !br_ctor || !res_ctor) {
        if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
        return NULL;
    }

    jstring fr_name = (*env)->NewStringUTF(env, "25");
    jobject fr = (*env)->NewObject(env, fr_cls, fr_ctor, (jint)0, fr_name);
    jobjectArray fr_arr = (*env)->NewObjectArray(env, 1, fr_cls, fr);

    jint bitrate_value = stream_type == 0 ? 2048 : 512;
    const char *bitrate_name = stream_type == 0 ? "2048K" : "512K";
    jstring br_name = (*env)->NewStringUTF(env, bitrate_name);
    jobject br = (*env)->NewObject(env, br_cls, br_ctor, (jint)0, bitrate_value, br_name);
    jobjectArray br_arr = (*env)->NewObjectArray(env, 1, br_cls, br);

    const char *res_name_utf8 = stream_type == 0 ? "1920x1080" : "640x480";
    jstring res_name = (*env)->NewStringUTF(env, res_name_utf8);
    jint max_br = stream_type == 0 ? 8192 : 2048;
    jint min_br = stream_type == 0 ? 32 : 16;
    jobject res = (*env)->NewObject(env, res_cls, res_ctor,
        (jint)0, res_name, fr_arr, br_arr, max_br, min_br);
    if (!res) {
        if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
        return NULL;
    }
    jobjectArray out = (*env)->NewObjectArray(env, 1, res_cls, res);
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        return NULL;
    }
    return out;
}

JNIEXPORT jint JNICALL
Java_com_mobile_streamconfig_StreamConfigJNI_getStreamConfig(JNIEnv *env, jobject thiz,
        jint channel, jobject get_ability, jobject get_compress, jobject set_compress) {
    (void)env; (void)thiz; (void)channel; (void)get_ability; (void)get_compress; (void)set_compress;
    return (jint)handle_alloc();
}

JNIEXPORT void JNICALL
Java_com_mobile_streamconfig_StreamConfigJNI_freeStreamConfig(JNIEnv *env, jobject thiz, jint handle) {
    (void)env; (void)thiz;
    if (!valid_handle(handle)) return;
    lock_table();
    handle_used[handle - 1] = 0;
    unlock_table();
}

JNIEXPORT jint JNICALL
Java_com_mobile_streamconfig_StreamConfigJNI_getLastError(JNIEnv *env, jobject thiz, jint handle) {
    (void)env; (void)thiz;
    if (!valid_handle(handle)) return -1;
    return (jint)handle_last_error[handle - 1];
}

JNIEXPORT jboolean JNICALL
Java_com_mobile_streamconfig_StreamConfigJNI_isSupportSubStream(JNIEnv *env, jobject thiz, jint handle) {
    (void)env; (void)thiz;
    if (!valid_handle(handle)) return JNI_FALSE;
    return handle_substream[handle - 1] ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_mobile_streamconfig_StreamConfigJNI_setNotSupportSubStream(JNIEnv *env, jobject thiz, jint handle) {
    (void)env; (void)thiz;
    if (valid_handle(handle)) handle_substream[handle - 1] = 0;
}

JNIEXPORT void JNICALL
Java_com_mobile_streamconfig_StreamConfigJNI_setNeedtoUpdateAbility(JNIEnv *env, jobject thiz, jint handle) {
    (void)env; (void)thiz; (void)handle;
}

JNIEXPORT jobjectArray JNICALL
Java_com_mobile_streamconfig_StreamConfigJNI_getSupportedResolutions(JNIEnv *env, jobject thiz,
        jint handle, jint stream_type) {
    (void)thiz;
    if (!valid_handle(handle)) return NULL;
    return make_resolution_array(env, stream_type == 0 ? 0 : 1);
}

JNIEXPORT jobject JNICALL
Java_com_mobile_streamconfig_StreamConfigJNI_getStreamParameter(JNIEnv *env, jobject thiz, jint handle) {
    (void)thiz;
    if (!valid_handle(handle)) return NULL;
    jclass cls = safe_find_class(env, "com/mobile/streamconfig/StreamPara");
    if (!cls) return NULL;
    jmethodID ctor = (*env)->GetMethodID(env, cls, "<init>", "(IIIIII)V");
    if (!ctor) return NULL;
    return (*env)->NewObject(env, cls, ctor,
        (jint)0, (jint)0, (jint)0, (jint)0, (jint)0, (jint)0);
}

JNIEXPORT jboolean JNICALL
Java_com_mobile_streamconfig_StreamConfigJNI_setStreamParameter(JNIEnv *env, jobject thiz,
        jint handle, jobject para) {
    (void)env; (void)thiz; (void)para;
    return valid_handle(handle) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_mobile_streamconfig_StreamConfigJNI_isSupportQualityLevel(JNIEnv *env, jobject thiz,
        jint handle, jint stream_type) {
    (void)env; (void)thiz; (void)stream_type;
    return valid_handle(handle) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jint JNICALL
Java_com_mobile_streamconfig_StreamConfigJNI_getQualityLevel(JNIEnv *env, jobject thiz,
        jint handle, jint stream_type, jint network_type) {
    (void)env; (void)thiz; (void)stream_type; (void)network_type;
    if (!valid_handle(handle)) return -1;
    return 0; /* CLEAR_LEVEL */
}

JNIEXPORT jboolean JNICALL
Java_com_mobile_streamconfig_StreamConfigJNI_setQualityLevel(JNIEnv *env, jobject thiz,
        jint handle, jint stream_type, jint network_type, jobject out_value) {
    (void)stream_type; (void)network_type;
    if (!valid_handle(handle)) return JNI_FALSE;
    if (out_value) {
        jclass cls = (*env)->GetObjectClass(env, out_value);
        if (cls) {
            jfieldID field = (*env)->GetFieldID(env, cls, "value", "I");
            if (field) (*env)->SetIntField(env, out_value, field, (jint)0);
            if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
        }
    }
    return JNI_TRUE;
}

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *vm, void *reserved) {
    (void)vm; (void)reserved;
    return JNI_VERSION_1_6;
}
