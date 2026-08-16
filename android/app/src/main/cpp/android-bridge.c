#include <jni.h>

#include "mobile-ui.h"

JNIEXPORT void JNICALL
Java_io_github_harminoff_broguece_BrogueActivity_nativeSetSafeInsets(
    JNIEnv *env, jobject activity, jint left, jint top, jint right, jint bottom,
    jintArray cutouts, jfloat density)
{
    (void)env;
    (void)activity;
    (void)density;
    if (cutouts) {
        jsize length = (*env)->GetArrayLength(env, cutouts);
        jint *values = (*env)->GetIntArrayElements(env, cutouts, NULL);
        if (values) {
            mobileUiSetCutouts((const int *)values, (int)(length / 4));
            (*env)->ReleaseIntArrayElements(env, cutouts, values, JNI_ABORT);
        }
    } else {
        mobileUiSetCutouts(NULL, 0);
    }
    mobileUiSetInsets((int)left, (int)top, (int)right, (int)bottom);
}
