#include <string.h>
#include <jni.h> 

jstring Java_com_example_hellojni_HelloJni_stringFromJNI( JNIEnv* env,
                                                  jobject thiz )
{
//	LOGE("stringFromJNI");
//	jclass clsString = (*env)->FindClass(env, "java/lang/String");
    static jclass stringClass = NULL;
    if (stringClass == NULL) {
        jclass localRefCls =
            (*env)->FindClass(env, "java/lang/String");
        if (localRefCls == NULL) {
            return NULL; /* exception thrown */
        }
        /* Create a global reference */
        stringClass = (*env)->NewGlobalRef(env, localRefCls);

        /* The local reference is no longer useful */
        (*env)->DeleteLocalRef(env, localRefCls);

        /* Is the global reference created successfully? */
        if (stringClass == NULL) {
            return NULL; /* out of memory exception thrown */
        }
    }
	return (*env)->NewStringUTF(env, "Hello from JNI XXXXXXXX!");
}

jobject Java_com_example_hellojni_HelloJni_objectFromJNI( JNIEnv* env,
                                                  jobject thiz )
{
	jclass sv = (*env)->FindClass(env, "android/widget/TextView");
	if(sv!=NULL){
//		jclass globalClass = (env->NewGlobalRef(sv));
	}
}