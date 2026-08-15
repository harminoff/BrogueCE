#include <jni.h>

#include "mobile-ui.h"

JNIEXPORT void JNICALL
Java_io_github_harminoff_broguece_BrogueActivity_nativeSetSafeInsets(
    JNIEnv *env, jobject activity, jint left, jint top, jint right, jint bottom,
    jintArray cutouts, jfloat density)
{
    (void)env;
    (void)activity;
    (void)cutouts;
    (void)density;
    mobileUiSetInsets((int)left, (int)top, (int)right, (int)bottom);
}
