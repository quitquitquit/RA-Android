#pragma once
#ifdef __ANDROID__
#include <SDL.h>
#include <jni.h>
#include <string>
namespace ra2mp {
struct LobbyBridge {
    JNIEnv* env=static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity=env ? static_cast<jobject>(SDL_AndroidGetActivity()) : nullptr;
    jclass type=activity ? env->GetObjectClass(activity) : nullptr;
    ~LobbyBridge() {
        if (type) env->DeleteLocalRef(type);
        if (activity) env->DeleteLocalRef(activity);
    }
    bool ok() {
        if (!env) return false;
        if (!env->ExceptionCheck()) return true;
        env->ExceptionClear();
        return false;
    }
    bool start(int fd,const std::string& ip,int port) {
        if (!type) return false;
        auto id=env->GetMethodID(type,"startLobbyTls","(ILjava/lang/String;I)V");
        if (!ok() || !id) return false;
        auto host=env->NewStringUTF(ip.c_str());
        if (!ok() || !host) return false;
        env->CallVoidMethod(activity,id,fd,host,port);
        env->DeleteLocalRef(host);
        return ok();
    }
    void notify(const char* method,const std::string& info) {
        if (!type) return;
        auto id=env->GetMethodID(type,method,"(Ljava/lang/String;)V");
        if (!ok() || !id) return;
        auto text=env->NewStringUTF(info.c_str());
        if (!ok() || !text) return;
        env->CallVoidMethod(activity,id,text);
        env->DeleteLocalRef(text);
        ok();
    }
    std::string poll() {
        if (!type) return {};
        auto id=env->GetMethodID(type,"takeLobbyAuth","()Ljava/lang/String;");
        if (!ok() || !id) return {};
        auto s=static_cast<jstring>(env->CallObjectMethod(activity,id));
        if (!ok() || !s) return {};
        const char* data=env->GetStringUTFChars(s,nullptr);
        std::string result=data ? data : "";
        if(data) env->ReleaseStringUTFChars(s,data);
        env->DeleteLocalRef(s);
        ok();
        return result;
    }
};
}
#endif
