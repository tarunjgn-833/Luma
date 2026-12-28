#include <android/bitmap.h>
#include "engine.h"
#include <exception>
extern "C" JNIEXPORT jboolean JNICALL
Java_dev_luma_Main_grade(JNIEnv* env,jclass,jobject image,jstring text) {
    AndroidBitmapInfo info{};
    if(AndroidBitmap_getInfo(env,image,&info)!=0 || info.format!=ANDROID_BITMAP_FORMAT_RGBA_8888)
        return JNI_FALSE;
    const char* data=env->GetStringUTFChars(text,nullptr);
    if(!data) return JNI_FALSE;
    luma::Look look;
    try { look=luma::parse(data); }
    catch(...) { env->ReleaseStringUTFChars(text,data); return JNI_FALSE; }
    env->ReleaseStringUTFChars(text,data);
    void* pixels=nullptr;
    if(AndroidBitmap_lockPixels(env,image,&pixels)!=0) return JNI_FALSE;
    bool ok=true;
    try {
        luma::process({static_cast<uint8_t*>(pixels),info.width,info.height,info.stride,
                       size_t(info.stride)*info.height},look);
    } catch(...) { ok=false; }
    return AndroidBitmap_unlockPixels(env,image)==0 && ok;
}
