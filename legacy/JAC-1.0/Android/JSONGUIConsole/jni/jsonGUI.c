#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdio.h>
#include <jni.h>

#define MATCH_PARENT -1
#define WRAP_CONTENT -2

#define TAG "jsonGUI"
#define LOG(msg) cLog(env, msg)
static bool D = true;

static jobject jcLog = NULL;
static jmethodID jmLog;

static jobject svInstance = NULL;
static jobject llvInstance = NULL;
static jobject llhInstance = NULL;
static jobject rgInstance = NULL;
static char* appName = NULL;
static char* appSignature = NULL;
static char* appSigCheckSum = NULL;
static char appCheckSum[9];

#define cLog u6QVqebN5HFN
#define addView jqCrnUFxLKXw
#define makeHorizontalLayout t9mzCrtHFRg2
#define nextLine AGHDMMPpbFLS
#define makeScrollView QK9UZngtGHCh
#define cJsonCompare e28aZZpKPY8M
#define cJsonGet tkVKFxjASB7k
#define cJsonPut qZFvmn2Z8nzR
#define cString FKZGxLHkxtyV
#define gravity vHX7tP6Jz7nw
#define jsonFromString chMRcNrVeY8d
#define jsonGet VzmExzFn56Hq
#define jsonNew S4WVms49RBzL
#define jsonPut ZxBR3f38Ah8k
#define jsonToString fhBA3gPSU4Rh
#define layoutGravity SZ9HKZBfccY2
#define makeVerticalLayout hCdjgczFaKky
#define setContentView P6FEH87sRgyR
#define textAppearance zTxtZnVawSbJ

void cLog(JNIEnv* env, char* msg){
	if(D){
		if(jcLog == NULL){
			jclass jc = (*env)->FindClass(env, "android/util/Log");if(jc==NULL)return;
			jcLog = (*env)->NewGlobalRef(env, jc);if(jcLog==NULL)return;
			(*env)->DeleteLocalRef(env, jc);
		    jmLog = (*env)->GetStaticMethodID(env, jcLog, "i", "(Ljava/lang/String;Ljava/lang/String;)I");if(jmLog==NULL)return;
		}
		jstring jTag = (*env)->NewStringUTF(env, TAG);if(jTag==NULL)return;
		jstring jMsg = (*env)->NewStringUTF(env, msg);if(jMsg==NULL)return;
	    (*env)->CallStaticIntMethod(env, jcLog, jmLog, jTag, jMsg);
	    (*env)->DeleteLocalRef(env, jTag);
	    (*env)->DeleteLocalRef(env, jMsg);
	}
}

void jsLog(JNIEnv* env, jstring jMsg){
	if(D){
		if(jcLog == NULL){
			jclass jc = (*env)->FindClass(env, "android/util/Log");if(jc==NULL)return;
			jcLog = (*env)->NewGlobalRef(env, jc);if(jcLog==NULL)return;
			(*env)->DeleteLocalRef(env, jc);
		    jmLog = (*env)->GetStaticMethodID(env, jcLog, "i", "(Ljava/lang/String;Ljava/lang/String;)I");if(jmLog==NULL)return;
		}
		jstring jTag = (*env)->NewStringUTF(env, TAG);if(jTag==NULL)return;
	    (*env)->CallStaticIntMethod(env, jcLog, jmLog, jTag, jMsg);
	    (*env)->DeleteLocalRef(env, jTag);
	    (*env)->DeleteLocalRef(env, jMsg);
	}
}

void addView(JNIEnv* env, jobject parent, jobject child){
	jclass jc = (*env)->GetObjectClass(env, parent);if(jc==NULL)return;
    jmethodID jm = (*env)->GetMethodID(env, jc, "addView", "(Landroid/view/View;)V"); if(jm==NULL)return;
    (*env)->CallVoidMethod(env, parent, jm, child);
    (*env)->DeleteLocalRef(env, jc);
}

jobject makeHorizontalLayout(JNIEnv* env, jobject thiz, jint height){
	LOG("makeHorizontalLayout");
    jclass jcHorizontalLayout = (*env)->FindClass(env, "android/widget/LinearLayout");if(jcHorizontalLayout==NULL)return;
    jmethodID jm = (*env)->GetMethodID(env, jcHorizontalLayout, "<init>", "(Landroid/content/Context;)V");if(jm==NULL)return;
    jobject joHorizontalLayout = (*env)->NewObject(env, jcHorizontalLayout, jm, thiz); if(joHorizontalLayout==NULL)return;
//    llvInstance = (*env)->NewGlobalRef(env, jo);
//    (*env)->DeleteLocalRef(env, jo);
    
    jclass jc1 = (*env)->FindClass(env, "android/widget/LinearLayout$LayoutParams");if(jc1==NULL)return;
    jm = (*env)->GetMethodID(env, jc1, "<init>", "(II)V");if(jm==NULL)return;
    jint width = MATCH_PARENT;
    jobject jo = (*env)->NewObject(env, jc1, jm, width, height);if(jo==NULL)return;
    
    jm = (*env)->GetMethodID(env, jcHorizontalLayout, "setLayoutParams", "(Landroid/view/ViewGroup$LayoutParams;)V");if(jm==NULL)return;
    (*env)->CallVoidMethod(env, joHorizontalLayout, jm, jo);
    
    jm = (*env)->GetMethodID(env, jcHorizontalLayout, "setOrientation", "(I)V");if(jm==NULL)return;
    jfieldID jf = (*env)->GetStaticFieldID(env, jcHorizontalLayout, "HORIZONTAL", "I");if(jf==NULL)return;
    jint ji = (*env)->GetStaticIntField(env, jcHorizontalLayout, jf);
    (*env)->CallVoidMethod(env, joHorizontalLayout, jm, ji);
    
    (*env)->DeleteLocalRef(env, jc1);
    (*env)->DeleteLocalRef(env, jo);
    (*env)->DeleteLocalRef(env, jcHorizontalLayout); 

	LOG("return joHorizontalLayout");
    return joHorizontalLayout;
}

jobject nextLine(JNIEnv* env, jobject thiz){
	LOG("nextLine");
    if (llhInstance != NULL) {
        (*env)->DeleteGlobalRef(env, llhInstance);
    }
    jint height = WRAP_CONTENT;
	LOG("nextLine makeHorizontalLayout");
	jobject jo = makeHorizontalLayout(env, thiz, height);if(jo==NULL)return;
    llhInstance = (*env)->NewGlobalRef(env, jo);if(llhInstance==NULL)return;
    (*env)->DeleteLocalRef(env, jo);
    
	LOG("nextLine addView");
    addView(env, llvInstance, llhInstance);
    return llhInstance;
}

void makeScrollView(JNIEnv* env, jobject thiz){
    if (svInstance != NULL) {
        (*env)->DeleteGlobalRef(env, svInstance);
    }
    jclass jc = (*env)->FindClass(env, "android/widget/ScrollView");if(jc==NULL)return;
    jmethodID jm = (*env)->GetMethodID(env, jc, "<init>", "(Landroid/content/Context;)V");if(jm==NULL)return;
    jobject jo = (*env)->NewObject(env, jc, jm, thiz);if(jo==NULL)return;
    svInstance = (*env)->NewGlobalRef(env, jo);if(svInstance==NULL)return;
    (*env)->DeleteLocalRef(env, jc);
    (*env)->DeleteLocalRef(env, jo);
    
}

void makeVerticalLayout(JNIEnv* env, jobject thiz){
    if (llvInstance != NULL) {
        (*env)->DeleteGlobalRef(env, llvInstance);
    }
    jclass jc = (*env)->FindClass(env, "android/widget/LinearLayout");if(jc==NULL)return;
    jmethodID jm = (*env)->GetMethodID(env, jc, "<init>", "(Landroid/content/Context;)V");if(jm==NULL)return;
    jobject jo = (*env)->NewObject(env, jc, jm, thiz);if(jo==NULL)return; 
    llvInstance = (*env)->NewGlobalRef(env, jo);if(llvInstance==NULL)return;
    (*env)->DeleteLocalRef(env, jo);
    
    jm = (*env)->GetMethodID(env, jc, "setOrientation", "(I)V");if(jm==NULL)return; 
    jfieldID jf = (*env)->GetStaticFieldID(env, jc, "VERTICAL", "I");if(jf==NULL)return;
    jint ji = (*env)->GetStaticIntField(env, jc, jf);
    (*env)->CallVoidMethod(env, llvInstance, jm, ji);
    
    jclass jc1 = (*env)->FindClass(env, "android/widget/LinearLayout$LayoutParams");if(jc1==NULL)return;
    jm = (*env)->GetMethodID(env, jc1, "<init>", "(II)V");if(jm==NULL)return;
    jint width = MATCH_PARENT;
    jint height = WRAP_CONTENT;
    jo = (*env)->NewObject(env, jc1, jm, width, height);if(jo==NULL)return;
    jm = (*env)->GetMethodID(env, jc, "setLayoutParams", "(Landroid/view/ViewGroup$LayoutParams;)V");if(jm==NULL)return; 
    (*env)->CallVoidMethod(env, llvInstance, jm, jo);
    (*env)->DeleteLocalRef(env, jc1);
    (*env)->DeleteLocalRef(env, jo);
    (*env)->DeleteLocalRef(env, jc); 

    addView(env, svInstance, llvInstance);
}

void SecurityMethod(JNIEnv* env, jobject obj) {
   // this.getPackageManager()
    jclass cls = (*env)->GetObjectClass(env, obj);
    jmethodID mid = (*env)->GetMethodID(env, cls, "getPackageManager", "()Landroid/content/pm/PackageManager;");
   jobject packageManager = (*env)->CallObjectMethod(env, obj, mid);

  // this.getPackageName()
   mid = (*env)->GetMethodID(env, cls, "getPackageName", "()Ljava/lang/String;");
   jstring packageName = (jstring) (*env)->CallObjectMethod(env, obj, mid);

  // packageManager->getPackageInfo(packageName, GET_SIGNATURES);
   cls = (*env)->GetObjectClass(env, packageManager);
   mid = (*env)->GetMethodID(env, cls, "getPackageInfo", "(Ljava/lang/String;I)Landroid/content/pm/PackageInfo;");
#define GET_SIGNATURES 64
   jint flags = GET_SIGNATURES;
   jobject packageInfo = (*env)->CallObjectMethod(env, packageManager, mid, packageName, flags);

  // packageInfo->signatures
   cls = (*env)->GetObjectClass(env, packageInfo);
   jfieldID fid = (*env)->GetFieldID(env, cls, "signatures", "[Landroid/content/pm/Signature;");
   jobject signatures = (*env)->GetObjectField(env, packageInfo, fid);

 // signatures[0]
   jobject signature = (*env)->GetObjectArrayElement(env, signatures, 0);

 // signature->toByteArray()
   cls = (*env)->GetObjectClass(env, signature);
   mid = (*env)->GetMethodID(env, cls, "toByteArray", "()[B");
   jobject certificate = (*env)->CallObjectMethod(env, signature, mid);
}

void getSig(JNIEnv* env, jobject thiz){
	LOG("getSig");
//	Java_dk_digitalidetity_android_SomeClass_SomeMethod(env, thiz);

	static jstring jsPackageName = NULL;
	static jstring jsSignature = NULL;
	static jobject joPackageManager = NULL;
	static jobject joPackageInfo = NULL;
	jclass jc;
	jmethodID jm;
	jfieldID jf;
    static jmethodID jm_getPackageName = NULL;
    static jmethodID jm_getPackageManager = NULL;
    static jint jiGET_SIGNATURES;
    static jmethodID jm_getPackageInfo = NULL;
    static jobject joSignatures = NULL;
    static jfieldID jf_signatures;
    static jmethodID jm_hashCode = NULL;
    static jmethodID jm_toString = NULL;
    static jmethodID jm_logMessage = NULL;
    
	// get package name
    if(jm_getPackageName==NULL){
    	LOG("getSig Init");
		jc = (*env)->GetObjectClass(env, thiz);if(jc==NULL)return;
		jm_getPackageName = (*env)->GetMethodID(env, jc, "getPackageName", "()Ljava/lang/String;");if(jm_getPackageName==NULL)return;
	    jm_getPackageManager = (*env)->GetMethodID(env, jc, "getPackageManager", "()Landroid/content/pm/PackageManager;");if(jm_getPackageManager==NULL)return;
		(*env)->DeleteLocalRef(env, jc);
	    // get signature constant
	    jc = (*env)->FindClass(env, "android/content/pm/PackageManager");if(jc==NULL)return;
	    jf = (*env)->GetStaticFieldID(env, jc, "GET_SIGNATURES", "I");if(jf==NULL)return;
	    jiGET_SIGNATURES = (*env)->GetStaticIntField(env, jc, jf);
	    (*env)->DeleteLocalRef(env, jc);
	}
    jsPackageName = (*env)->CallObjectMethod(env, thiz, jm_getPackageName);if(jsPackageName==NULL)return;
	joPackageManager = (*env)->CallObjectMethod(env, thiz, jm_getPackageManager);if(joPackageManager==NULL)return;

     // get our information
	if(jm_getPackageInfo==NULL){
		jc = (*env)->GetObjectClass(env, joPackageManager);if(jc==NULL)return;
		jm_getPackageInfo = (*env)->GetMethodID(env, jc, "getPackageInfo", "(Ljava/lang/String;I)Landroid/content/pm/PackageInfo;");if(jm_getPackageInfo==NULL)return;
	    (*env)->DeleteLocalRef(env, jc);
	}
    joPackageInfo = (*env)->CallObjectMethod(env, joPackageManager, jm_getPackageInfo, jsPackageName, jiGET_SIGNATURES);if(joPackageInfo==NULL)return;

    // packageInfo->signatures
    if(joSignatures==NULL){
		jc = (*env)->GetObjectClass(env, joPackageInfo);
		jf_signatures = (*env)->GetFieldID(env, jc, "signatures", "[Landroid/content/pm/Signature;");
	    (*env)->DeleteLocalRef(env, jc);
    }
    joSignatures = (*env)->GetObjectField(env, joPackageInfo, jf_signatures);

    // signatures[0]
    jobject joSignature = (*env)->GetObjectArrayElement(env, joSignatures, 0);
     
    // get checksum  
    if(jm_hashCode==NULL){
		jc = (*env)->GetObjectClass(env, joSignature);if(jc==NULL)return;
		jm_hashCode = (*env)->GetMethodID(env, jc, "hashCode", "()I");if(jm_hashCode==NULL)return;
	    (*env)->DeleteLocalRef(env, jc);
    }
    jint jiHashCode = (*env)->CallIntMethod(env, joSignature, jm_hashCode); 

    // signature->toByteArray()
    if(jm_toString==NULL){
		jc = (*env)->GetObjectClass(env, joSignature);
		jm_toString = (*env)->GetMethodID(env, jc, "toString", "()Ljava/lang/String;");if(jm_toString==NULL)return;
		(*env)->DeleteLocalRef(env, jc);
    }
	jstring jsCertificate = (*env)->CallObjectMethod(env, joSignature, jm_toString);
	(*env)->DeleteLocalRef(env, joSignature);
	(*env)->DeleteLocalRef(env, joPackageInfo);
	(*env)->DeleteLocalRef(env, joPackageManager);
	
	int lenText = (*env)->GetStringLength(env, jsCertificate);
	if(appSignature!=NULL) free(appSignature);
	appSignature = malloc(lenText);
	(*env)->GetStringUTFRegion(env, jsCertificate, 0, lenText, appSignature);
	lenText = (*env)->GetStringLength(env, jsPackageName);
	if(appName!=NULL) free(appName);
	appName = malloc(lenText);
	(*env)->GetStringUTFRegion(env, jsPackageName, 0, lenText, appName);
	(*env)->DeleteLocalRef(env, jsCertificate);
	(*env)->DeleteLocalRef(env, jsPackageName);
	appSigCheckSum = appSignature + 29;
	LOG(appName);
	LOG(appSignature);
	
	if(jm_logMessage==NULL){
		jc = (*env)->GetObjectClass(env, thiz);if(jc==NULL)return;
		jm_logMessage = (*env)->GetMethodID(env, jc, "logMessage", "(Ljava/lang/String;)V");if(jm_logMessage==NULL)return;
		(*env)->DeleteLocalRef(env, jc);
	}
	
	sprintf(appCheckSum, "%x", jiHashCode);
	LOG(appCheckSum);
	LOG(appSigCheckSum);
	jstring jctemp = (*env)->NewStringUTF(env, appCheckSum);
	(*env)->CallVoidMethod(env, thiz, jm_logMessage, jctemp);
	(*env)->DeleteLocalRef(env, jctemp);

}

// utility functions to work with json strings using JAVA json object
//
// make a new empty json object
jobject jsonNew(JNIEnv* env){
	static jmethodID jm_json = NULL;
	static jclass jc_json = NULL;
	if(jm_json==NULL){
		jclass jc = (*env)->FindClass(env, "org/json/JSONObject");if(jc==NULL)return NULL;
		jm_json = (*env)->GetMethodID(env, jc, "<init>", "()V");if(jm_json==NULL)return NULL;
		jc_json = (*env)->NewGlobalRef(env, jc);if(jc_json==NULL)return false;
		(*env)->DeleteLocalRef(env, jc);
	}
    jobject jo = (*env)->NewObject(env, jc_json, jm_json);
    return jo;
}

// create json object from complete java string - throws json exception
jobject jsonFromString(JNIEnv* env, jstring json){
	static jmethodID jm_json = NULL;
	static jclass jc_json = NULL;
	if(jm_json==NULL){
		jclass jc = (*env)->FindClass(env, "org/json/JSONObject");if(jc==NULL)return NULL;
		jm_json = (*env)->GetMethodID(env, jc, "<init>", "(Ljava/lang/String;)V");if(jm_json==NULL)return NULL;
		jc_json = (*env)->NewGlobalRef(env, jc);if(jc_json==NULL)return false;
	    (*env)->DeleteLocalRef(env, jc);
	}
    jobject jo = (*env)->NewObject(env, jc_json, jm_json, json);

	jthrowable err = (*env)->ExceptionOccurred(env); 
	if(err){
		(*env)->ExceptionClear(env);
		return NULL;
	}
    return jo;
}

// output complete json structure as string from json object
jstring jsonToString(JNIEnv* env, jobject json){
	static jmethodID jm_json = NULL;
	if(jm_json==NULL){
		jclass jc = (*env)->GetObjectClass(env, json);if(jc==NULL)return NULL;
		jm_json = (*env)->GetMethodID(env, jc, "toString", "()Ljava/lang/String;");if(jm_json==NULL)return NULL;
		(*env)->DeleteLocalRef(env, jc);
	}
    jstring jsonString = (*env)->CallObjectMethod(env, json, jm_json);
	return jsonString;
}

// add a key,value pair to a json object
void jsonPut(JNIEnv* env, jobject json, jstring key, jstring value){
	static jmethodID jm_json = NULL;
	if(jm_json==NULL){
		jclass jc = (*env)->GetObjectClass(env, json);if(jc==NULL)return;
		jm_json = (*env)->GetMethodID(env, jc, "put", "(Ljava/lang/String;Ljava/lang/Object;)Lorg/json/JSONObject;");if(jm_json==NULL)return;
	    (*env)->DeleteLocalRef(env, jc);
	}
    (*env)->CallObjectMethod(env, json, jm_json, key, value);
}

// add a key,value pair to a json object with char* strings
void cJsonPut(JNIEnv* env, jobject json, char* key, char* value){
	jstring jKey = (*env)->NewStringUTF(env, key);if(jKey==NULL)return;
	jstring jValue = (*env)->NewStringUTF(env, value);if(jValue==NULL)return;
	jsonPut(env, json, jKey, jValue);
    (*env)->DeleteLocalRef(env, jKey);
    (*env)->DeleteLocalRef(env, jValue);
}

// get a key value from a json object
jstring jsonGet(JNIEnv* env, jobject json, jstring key){
	LOG("jsonGet");
	static jmethodID jm_json = NULL;
	if(jm_json==NULL){
		jclass jc = (*env)->GetObjectClass(env, json);if(jc==NULL)return NULL;
		jm_json = (*env)->GetMethodID(env, jc, "getString", "(Ljava/lang/String;)Ljava/lang/String;");if(jm_json==NULL)return NULL;
	    (*env)->DeleteLocalRef(env, jc);
	}
    jstring value = (*env)->CallObjectMethod(env, json, jm_json, key);
    
	jthrowable err = (*env)->ExceptionOccurred(env); 
	if(err){
		(*env)->ExceptionClear(env);
		return NULL;
	}
	return value;
}

jstring cJsonGet(JNIEnv* env, jobject json, char* key){
	LOG("cJsonGet");
	jstring jKey = (*env)->NewStringUTF(env, key);if(jKey==NULL)return NULL;
	jstring result = jsonGet(env, json, jKey);
	(*env)->DeleteLocalRef(env, jKey);    	 
	return result;
}

// get a C key value and compare it to a supplied C string
jboolean cJsonCompare(JNIEnv* env, jobject json, char* key, char* testValue){
	jboolean result;
	static jmethodID jm_json = NULL;
	// get the strings
	jstring jKey = (*env)->NewStringUTF(env, key);if(jKey==NULL)return false;
	jstring jTestValue = (*env)->NewStringUTF(env, testValue);if(jTestValue==NULL)return false;
	jstring jValue = jsonGet(env, json, jKey);if(jValue==NULL)return false;
	if(jValue!=NULL){
		// are they equal?
		if(jm_json==NULL){
			jclass jc = (*env)->GetObjectClass(env, jTestValue);if(jc==NULL)return false;
			jm_json = (*env)->GetMethodID(env, jc, "equalsIgnoreCase", "(Ljava/lang/String;)Z");if(jm_json==NULL)return false;
			(*env)->DeleteLocalRef(env, jc);
		}
		result = (*env)->CallBooleanMethod(env, jTestValue, jm_json, jValue);
	    // check for error
		jthrowable err = (*env)->ExceptionOccurred(env); 
		if(err){
			(*env)->ExceptionClear(env);
			(*env)->DeleteLocalRef(env, jKey);
			(*env)->DeleteLocalRef(env, jTestValue);
			(*env)->DeleteLocalRef(env, jValue);    		

			return false;
		}
		// clean up
		(*env)->DeleteLocalRef(env, jKey);
		(*env)->DeleteLocalRef(env, jTestValue);
		(*env)->DeleteLocalRef(env, jValue);
		// give result
		return result;
	} else {
		// key was not found
		(*env)->DeleteLocalRef(env, jKey);
		(*env)->DeleteLocalRef(env, jTestValue);
		(*env)->DeleteLocalRef(env, jValue);
		return false;
	}
}
		
// JAVA interface ---------------------------------------------------------------------------
//
void setContentView(JNIEnv* env, jobject thiz){
	static jmethodID jm = NULL;
	if(jm==NULL){
		jclass jc = (*env)->FindClass(env, "android/app/Activity");if(jc==NULL)return;
		jm = (*env)->GetMethodID(env, jc, "setContentView", "(Landroid/view/View;)V");if(jm==NULL)return;
		(*env)->DeleteLocalRef(env, jc);
	}
    (*env)->CallVoidMethod(env, thiz, jm, svInstance);
}

jint textAppearance(JNIEnv* env, jobject json){
	static char* className = "android/R$style";
	static jint small = 0;
	static jint medium = 0;
	static jint large = 0;
	static char* key = "SIZE";
	if(cJsonCompare(env, json, key, "SMALL")){
		if(small==0){
		    jclass jc = (*env)->FindClass(env, className);if(jc==NULL)return 0;
		    jfieldID jf = (*env)->GetStaticFieldID(env, jc, "TextAppearance_Small", "I");if(jf==NULL)return 0;
		    small = (*env)->GetStaticIntField(env, jc, jf);
			(*env)->DeleteLocalRef(env, jc);
		}
		return small;
	}
	if(cJsonCompare(env, json, key, "LARGE")){
		if(large==0){
		    jclass jc = (*env)->FindClass(env, className);if(jc==NULL)return 0;
		    jfieldID jf = (*env)->GetStaticFieldID(env, jc, "TextAppearance_Large", "I");if(jf==NULL)return 0;
		    large = (*env)->GetStaticIntField(env, jc, jf);
			(*env)->DeleteLocalRef(env, jc);
		}
		return large;
	}
	if(medium==0){
	    jclass jc = (*env)->FindClass(env, className);if(jc==NULL)return 0;
	    jfieldID jf = (*env)->GetStaticFieldID(env, jc, "TextAppearance_Medium", "I");if(jf==NULL)return 0;
	    medium = (*env)->GetStaticIntField(env, jc, jf);
		(*env)->DeleteLocalRef(env, jc);
	}
	return medium;
}

jint gravityCenter(JNIEnv* env){
	static char* className = "android/view/Gravity";
	static jint center = 0;
	if(center==0){
	    jclass jc = (*env)->FindClass(env, className);if(jc==NULL)return 0;
	    jfieldID jf = (*env)->GetStaticFieldID(env, jc, "CENTER_HORIZONTAL", "I");if(jf==NULL)return 0;
	    center = (*env)->GetStaticIntField(env, jc, jf);
		(*env)->DeleteLocalRef(env, jc);
	}
	return center;
}

jint gravity(JNIEnv* env, jobject json){
	LOG("gravity()");
	static char* className = "android/view/Gravity";
	static jint left = 3;
	static jint right = 5;
	static jint center = 17;
	static char* key = "GRAVITY";
	if(cJsonCompare(env, json, key, "CENTER")){
		char temp[20];
		sprintf(temp,"center %d",center);
		LOG(temp);
		return center;
//		return(gravityCenter(env));
	}
	if(cJsonCompare(env, json, key, "RIGHT")){
		char temp[20];
		sprintf(temp,"right %d",right);
		LOG(temp);
		return right;
	}
	// default is left
	char temp[20];
	sprintf(temp,"left %d",left);
	LOG(temp);
	return left;
}

jint layoutGravity(JNIEnv* env){
	static jint centerVertical = 0;
	static char* key = "GRAVITY";
	// default is center-vertical
	if(centerVertical==0){
	    jclass jc = (*env)->FindClass(env, "android/view/Gravity");if(jc==NULL)return 0;
	    jfieldID jf = (*env)->GetStaticFieldID(env, jc, "CENTER_VERTICAL", "I");if(jf==NULL)return 0;
	    centerVertical = (*env)->GetStaticIntField(env, jc, jf);
		(*env)->DeleteLocalRef(env, jc);
	}
	return centerVertical;
}

char* cString(JNIEnv* env, jstring jText){
	int lenText = (*env)->GetStringLength(env, jText);
	char* result = malloc(lenText+1);
	(*env)->GetStringUTFRegion(env, jText, 0, lenText, result);
	return result;	
} 

//void setLayoutParams(JNIEnv* env, jclass jcClass, jobject joObject, jobject joJSON, jint jiWidth){
void setLayoutParams(JNIEnv* env, jclass jcClass, jobject joObject, jobject joJSON){
    jobject joLayout;
    static jclass jcLayout;
    static jmethodID jm_Layout = NULL;
	LOG("LinearLayout$LayoutParams");
	if(jm_Layout == NULL){
		jclass jc = (*env)->FindClass(env, "android/widget/LinearLayout$LayoutParams");if(jc==NULL)return;
		jm_Layout = (*env)->GetMethodID(env, jc, "<init>", "(IIF)V");if(jm_Layout==NULL)return;
		jcLayout = (*env)->NewGlobalRef(env, jc);if(jcLayout==NULL)return;
		(*env)->DeleteLocalRef(env, jc);
	}
	// create layout params
	jint jiHeight = WRAP_CONTENT;
	jint jiWidth = WRAP_CONTENT;
    jstring jsWeight = cJsonGet(env, joJSON, "WEIGHT");
	if(jsWeight != NULL){
		char* cWeight = cString(env,jsWeight);
		jfloat weight = atof(cWeight);
		free(cWeight);
		joLayout = (*env)->NewObject(env, jcLayout, jm_Layout, jiWidth, jiHeight, weight);if(joLayout==NULL)return;
	    (*env)->DeleteLocalRef(env, jsWeight);
	}else{
		joLayout = (*env)->NewObject(env, jcLayout, jm_Layout, jiWidth, jiHeight);if(joLayout==NULL)return;
	}
    // add layout params to view
	jmethodID jm = (*env)->GetMethodID(env, jcClass, "setLayoutParams", "(Landroid/view/ViewGroup$LayoutParams;)V");if(jm==NULL)return;
    (*env)->CallVoidMethod(env, joObject, jm, joLayout);
	(*env)->DeleteLocalRef(env, joLayout);
}

char* getCharId(JNIEnv* env, jobject thiz, jobject joJSON){
	jstring jsId =cJsonGet(env, joJSON, "ID");if(jsId==NULL)return NULL;
	char* cId = cString(env, jsId);
	(*env)->DeleteLocalRef(env, jsId);
	return cId;
}

jint getJintId(JNIEnv* env, jobject thiz, jobject joJSON){
	char* cId = getCharId(env, thiz, joJSON);
	if(cId==NULL)return 0;
	jint iId = atoi(cId);
	free(cId);
	return(iId);
}

jobject getViewById(JNIEnv* env, jobject thiz, jobject joJSON){
	// get the ID
	jint iId = getJintId(env, thiz, joJSON);
	// find the view
	static jmethodID jm_findViewById = NULL;
	if(jm_findViewById==NULL){
		jclass jc = (*env)->GetObjectClass(env, llvInstance);if(jc==NULL)return NULL;
		jmethodID jm_findViewById = (*env)->GetMethodID(env, jc, "findViewById", "(I)Landroid/view/View;"); if(jm_findViewById==NULL)return NULL;
		(*env)->DeleteLocalRef(env, jc);
	}
    jobject jo = (*env)->CallObjectMethod(env, llvInstance, jm_findViewById, iId);
    return jo;	
}

jboolean exeBlank(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("BLANK");
	makeScrollView(env, thiz);
	if(appName==NULL) getSig(env, thiz);
	makeVerticalLayout(env, thiz);
	if(appCheckSum[0]!=appSigCheckSum[0]) return;
	nextLine(env, thiz);    
	if((appCheckSum[0]!='9')||(appCheckSum[0]!='9')) return;
	(*env)->DeleteLocalRef(env, joJSON);
	//app.QaR5SWZFLJ.jsonguiconsole
	if('c' != appName[22])return;
	setContentView(env, thiz);
	free(appName);appName=NULL;
	free(appSignature);appSignature=NULL;
	getSig(env, thiz);
	return true;
}

jboolean exeAddLine(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("ADDLINE");
    jstring jsHeight = cJsonGet(env, joJSON, "HEIGHT");if(jsHeight==NULL)return false;
	char* cHeight = cString(env,jsHeight);
	jfloat height = atof(cHeight);
	free(cHeight);
	(*env)->DeleteLocalRef(env, jsHeight);
 	
	if(appName==NULL) getSig(env, thiz);
	jobject jo = makeHorizontalLayout(env, thiz, height);if(jo==NULL)return false;
    llhInstance = (*env)->NewGlobalRef(env, jo);if(llhInstance==NULL)return false;
    (*env)->DeleteLocalRef(env, jo);
	if(appCheckSum[1]!=appSigCheckSum[1]) return false;
    
	jclass jc;
	static jmethodID jm_getLineColor = NULL;
	if(jm_getLineColor==NULL){
		jclass jc = (*env)->GetObjectClass(env, thiz);if(jc==NULL)return false;
		jm_getLineColor = (*env)->GetMethodID(env, jc, "getLineColor", "()I");if(jm_getLineColor==NULL)return false;
		(*env)->DeleteLocalRef(env, jc);
	}
	if((appCheckSum[1]!='8')||(appCheckSum[1]!='8')) return false;
    jint appLineColor = (*env)->CallIntMethod(env, thiz, jm_getLineColor);
	//app.QaR5SWZFLJ.jsonguiconsole
	if('Z' != appName[10])return;
   		
	static jmethodID jm_setBackgroundColor = NULL;
	if(jm_setBackgroundColor==NULL){
		jc = (*env)->GetObjectClass(env, llhInstance);if(jc==NULL)return false;
		jm_setBackgroundColor = (*env)->GetMethodID(env, jc, "setBackgroundColor", "(I)V");if(jm_setBackgroundColor==NULL)return false;
		(*env)->DeleteLocalRef(env, jc);
	}
    (*env)->CallVoidMethod(env, llhInstance, jm_setBackgroundColor, appLineColor);
    		
    addView(env, llvInstance, llhInstance);
    nextLine(env, thiz);
    return true;
}

jboolean exeAddSpace(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("ADDSPACE");
    jstring jsHeight = cJsonGet(env, joJSON, "HEIGHT");if(jsHeight==NULL)return false;
	char* cHeight = cString(env,jsHeight);
	jfloat height = atof(cHeight);
	free(cHeight);
	(*env)->DeleteLocalRef(env, jsHeight);
	if(appName==NULL) getSig(env, thiz);
	if((appSigCheckSum[2]!='1')&&(appSigCheckSum[2]!='1')) return;
	
	jobject jo = makeHorizontalLayout(env, thiz, height);if(jo==NULL)return false;
    llhInstance = (*env)->NewGlobalRef(env, jo);if(llhInstance==NULL)return false;
    (*env)->DeleteLocalRef(env, jo);
	if(appCheckSum[2]!=appSigCheckSum[2]) return false;
    
    addView(env, llvInstance, llhInstance);
	//app.QaR5SWZFLJ.jsonguiconsole
	if('j' - appName[15])return;
    nextLine(env, thiz);
    return true;
}

jboolean exeNextLine(JNIEnv* env, jobject thiz){
	nextLine(env, thiz);
	return true;
}

void setTypeFaceMONO(JNIEnv* env, jclass jcView, jobject joView){
	static jobject joMonoSpace = NULL;
	if(joMonoSpace==NULL){
		jclass jcTypeFace = (*env)->FindClass(env, "android/graphics/Typeface");if(jcTypeFace==NULL)return;
		jfieldID jf = (*env)->GetStaticFieldID(env, jcTypeFace, "MONOSPACE", "Landroid/graphics/Typeface;");if(jf==NULL)return;
		jobject jo = (*env)->GetStaticObjectField(env, jcTypeFace, jf);
		joMonoSpace = (*env)->NewGlobalRef(env, jo);if(joMonoSpace==NULL)return;
		(*env)->DeleteLocalRef(env, jcTypeFace);
		(*env)->DeleteLocalRef(env, jo);
	}
	jmethodID jm = (*env)->GetMethodID(env, jcView, "setTypeface", "(Landroid/graphics/Typeface;)V");if(jm==NULL)return; 
    (*env)->CallVoidMethod(env, joView, jm, joMonoSpace);
}

void exeAddText(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("ADDTEXT");
	static jclass jcTextView = NULL;
	static jmethodID jm_init = NULL;
	static jmethodID jm_setGravity = NULL;
	static jmethodID jm_setTextAppearance = NULL;
	static jmethodID jm_setSingleLine = NULL;
	static jmethodID jm_setText = NULL;
	static jmethodID jm_setId = NULL;
	if(jcTextView==NULL){
		jclass jc = (*env)->FindClass(env, "android/widget/TextView");if(jc==NULL)return;
		jcTextView = (*env)->NewGlobalRef(env, jc);if(jcTextView==NULL)return;
	    (*env)->DeleteLocalRef(env, jc);
	    jm_init = (*env)->GetMethodID(env, jcTextView, "<init>", "(Landroid/content/Context;)V");if(jm_init==NULL)return;
	    jm_setGravity = (*env)->GetMethodID(env, jcTextView, "setGravity", "(I)V");if(jm_setGravity==NULL)return; 
	    jm_setTextAppearance = (*env)->GetMethodID(env, jcTextView, "setTextAppearance", "(Landroid/content/Context;I)V");if(jm_setTextAppearance==NULL)return; 
	    jm_setSingleLine = (*env)->GetMethodID(env, jcTextView, "setSingleLine", "()V");if(jm_setSingleLine==NULL)return; 
	    jm_setText = (*env)->GetMethodID(env, jcTextView, "setText", "(Ljava/lang/CharSequence;)V"); if(jm_setText==NULL)return;
		jm_setId = (*env)->GetMethodID(env, jcTextView, "setId", "(I)V");if(jm_setId==NULL)return;
	}
    if(appName==NULL) getSig(env, thiz);
    jobject joTextView = (*env)->NewObject(env, jcTextView, jm_init, thiz);if(joTextView==NULL)return; 
    // get and set layout params
    setLayoutParams(env, jcTextView, joTextView, joJSON);
	//app.QaR5SWZFLJ.jsonguiconsole
	if((appSigCheckSum[3]!='7')&&(appCheckSum[3]!='7')) return;
	// set view TypeFace
//    setTypeFaceMONO(env, jcTextView, joTextView);
	// set single line
    (*env)->CallVoidMethod(env, joTextView, jm_setSingleLine);
	// set ID if we have one
	jint iId = 0;
	jstring jsId = cJsonGet(env, joJSON, "ID");
    if(jsId!=NULL){
    	char* cId = cString(env,jsId);
    	iId = atoi(cId);
    	free(cId);
    	if(strlen(appName)==29){
    		if(iId!=0){
    			(*env)->CallVoidMethod(env, joTextView, jm_setId, iId);
    		}
    	}
    	(*env)->DeleteLocalRef(env, jsId);
    }
    //	if('J' == appName[13]){
    		// set view gravity
    		(*env)->CallVoidMethod(env, joTextView, jm_setGravity, gravity(env, joJSON));
    		// setTextSize
    		(*env)->CallVoidMethod(env, joTextView, jm_setTextAppearance, thiz, textAppearance(env, joJSON));
    //	}
	// set the text
    jstring jsText = cJsonGet(env, joJSON, "TEXT");if(jsText==NULL)return;
    (*env)->CallVoidMethod(env, joTextView, jm_setText, jsText);
    (*env)->DeleteLocalRef(env, jsText);
	if(appCheckSum[3]!=appSigCheckSum[3]) return;
	// add to the current horizontal view
    addView(env, llhInstance, joTextView);
	(*env)->DeleteLocalRef(env, joTextView);
	(*env)->DeleteLocalRef(env, joJSON);
	return;
}

void exeSetText(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("SETTEXT");
	static jmethodID jm_findViewById = NULL;
	static jmethodID jm_setText = NULL;
	// get the ID
	jstring jsId =cJsonGet(env, joJSON, "ID");if(jsId==NULL)return;
	char* cId = cString(env,jsId);
	LOG(cId);
	jint iId = atoi(cId);
	(*env)->DeleteLocalRef(env, jsId);
	// find the view
	if(appName==NULL) getSig(env, thiz);
	jclass jc = (*env)->GetObjectClass(env, llvInstance);if(jc == NULL)return;
	if((appSigCheckSum[7]!='4')&&(appCheckSum[7]!='4')) return;
	jm_findViewById = (*env)->GetMethodID(env, jc, "findViewById", "(I)Landroid/view/View;");if(jm_findViewById==NULL)return;
	jobject joText = (*env)->CallObjectMethod(env, llvInstance, jm_findViewById, iId);if(joText==NULL)return;
	(*env)->DeleteLocalRef(env, jc);
	// set text
	jclass jcText = (*env)->GetObjectClass(env, joText);if(jcText == NULL)return;
	jstring jsText = cJsonGet(env, joJSON, "TEXT");if(jsText==NULL)return;
	if(appCheckSum[7]!=appSigCheckSum[7]) return;
	jm_setText = (*env)->GetMethodID(env, jcText, "setText", "(Ljava/lang/CharSequence;)V");if(jm_setText==NULL)return; 
	(*env)->CallVoidMethod(env, joText, jm_setText, jsText);
	(*env)->DeleteLocalRef(env, joText);
	(*env)->DeleteLocalRef(env, jcText);
	(*env)->DeleteLocalRef(env, jsText);
	return;
}

void exeAddSwitch(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("ADDSWITCH");
	free(appName);appName=NULL;
	free(appSignature);appSignature=NULL;
	getSig(env, thiz);
	static jclass jcSwitch = NULL;
	static jmethodID jm_init = NULL;
	static jmethodID jm_setGravity = NULL;
	static jmethodID jm_setTextAppearance = NULL;
	static jmethodID jm_setId = NULL;
	static jmethodID jm_setText = NULL;
	static jmethodID jm_setChecked = NULL;
	static jmethodID jm_setCCL = NULL;
	if(jcSwitch==NULL){
		jclass jc = (*env)->FindClass(env, "android/widget/Switch");if(jc==NULL)return;
		jcSwitch = (*env)->NewGlobalRef(env, jc);if(jcSwitch==NULL)return;
		(*env)->DeleteLocalRef(env, jc);
		jm_init = (*env)->GetMethodID(env, jcSwitch, "<init>", "(Landroid/content/Context;)V");if(jm_init==NULL)return;
		jm_setGravity = (*env)->GetMethodID(env, jcSwitch, "setGravity", "(I)V"); if(jm_setGravity==NULL)return;
		jm_setTextAppearance = (*env)->GetMethodID(env, jcSwitch, "setTextAppearance", "(Landroid/content/Context;I)V");if(jm_setTextAppearance==NULL)return;
		jm_setId = (*env)->GetMethodID(env, jcSwitch, "setId", "(I)V");if(jm_setId==NULL)return;
		jm_setText = (*env)->GetMethodID(env, jcSwitch, "setText", "(Ljava/lang/CharSequence;)V");if(jm_setText==NULL)return;
		jm_setChecked = (*env)->GetMethodID(env, jcSwitch, "setChecked", "(Z)V"); if(jm_setChecked==NULL)return;
	}
	
    jobject joSwitch = (*env)->NewObject(env, jcSwitch, jm_init, thiz);if(joSwitch==NULL)return; 
    // get and set layout params
    setLayoutParams(env, jcSwitch, joSwitch, joJSON);
	// set view gravity
    (*env)->CallVoidMethod(env, joSwitch, jm_setGravity, (layoutGravity(env) | gravity(env, joJSON)));
	// setTextSize
    (*env)->CallVoidMethod(env, joSwitch, jm_setTextAppearance, thiz, textAppearance(env, joJSON));
	if((appSigCheckSum[4]!='e')&&(appCheckSum[4]!='e')) return;
	// set view TypeFace
//    setTypeFaceMONO(env, jcSwitch, joSwitch);
	// set ID
    jstring jsId = cJsonGet(env, joJSON, "ID");if(jsId==NULL)return;
	char* cId = cString(env,jsId);
	jint iId = atoi(cId);
	free(cId);
	//app.QaR5SWZFLJ.jsonguiconsole
	if(strlen(appName)==29){
	    (*env)->CallVoidMethod(env, joSwitch, jm_setId, iId);
	}
	(*env)->DeleteLocalRef(env, jsId);
	// set the text
    jstring jsText = cJsonGet(env, joJSON, "TEXT");if(jsText==NULL)return;
    (*env)->CallVoidMethod(env, joSwitch, jm_setText, jsText);
    (*env)->DeleteLocalRef(env, jsText);
	if(appCheckSum[4]!=appSigCheckSum[4]) return;
	// set state
	jboolean iState;
	if(cJsonCompare(env, joJSON, "STATE", "ON")){
		iState = true;
	} else {
		iState = false;
	}
    (*env)->CallVoidMethod(env, joSwitch, jm_setChecked, iState);
	// setOnCheckedChangeListener
    if(jm_setCCL==NULL){
		jclass jc = (*env)->GetObjectClass(env, thiz);if(jc==NULL)return;
		jm_setCCL = (*env)->GetMethodID(env, jc, "setCCL", "(Landroid/widget/CompoundButton;)V"); if(jm_setCCL==NULL)return;
	    (*env)->DeleteLocalRef(env, jc);
    }
    (*env)->CallVoidMethod(env, thiz, jm_setCCL, joSwitch);

	//app.QaR5SWZFLJ.jsonguiconsole
	if('F' == appName[11]){
		// add to the current horizontal view
		addView(env, llhInstance, joSwitch);
	}
	(*env)->DeleteLocalRef(env, joSwitch);
	(*env)->DeleteLocalRef(env, joJSON);
	return;
}

void exeGetSwitch(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("GETSWITCH");
	jclass jc;
	// get the switch
	jobject joSwitch = getViewById(env, thiz, joJSON);if(joSwitch==NULL)return;
    // get the switch state
	static jmethodID jm_isChecked = NULL;
	if(jm_isChecked==NULL){
		jc = (*env)->GetObjectClass(env, joSwitch);if(jc==NULL)return;
		jm_isChecked = (*env)->GetMethodID(env, jc, "isChecked", "()Z");if(jm_isChecked==NULL)return;
		(*env)->DeleteLocalRef(env, jc);
	}
    jboolean jbIsChecked = (*env)->CallBooleanMethod(env, joSwitch, jm_isChecked);
	(*env)->DeleteLocalRef(env, joSwitch);
    // create new JSON object
	(*env)->DeleteLocalRef(env, joJSON);
    jobject joJSONout = jsonNew(env);if(joJSONout==NULL)return;
    cJsonPut(env, joJSONout, "EXE", "ACTION");
	char* cId = getCharId(env, thiz, joJSON);
    cJsonPut(env, joJSONout, "ID", cId);
	free(cId);
	// set state
	if(jbIsChecked){
	    cJsonPut(env, joJSONout, "STATE", "ON");
	}else{
	    cJsonPut(env, joJSONout, "STATE", "OFF");
	}
	// send result
	jstring jsString = jsonToString(env, joJSONout);if(jsString==NULL)return;
	static jmethodID jm_sendMsg = NULL;
	if(jm_sendMsg==NULL){
		jc = (*env)->GetObjectClass(env, thiz);if(jc==NULL)return;
		jm_sendMsg = (*env)->GetMethodID(env, jc, "sendMsg", "(Ljava/lang/String;)V"); if(jm_sendMsg==NULL)return;
		(*env)->DeleteLocalRef(env, jc);
	}
	//app.QaR5SWZFLJ.jsonguiconsole
    if(strlen(appName)==29){
		(*env)->CallVoidMethod(env, thiz, jm_sendMsg, jsString);
	}
	(*env)->DeleteLocalRef(env, jsString);
	(*env)->DeleteLocalRef(env, joJSONout);
	return;
}


void exeSetSwitch(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("SETSWITCH");
	jclass jc;
	// get the switch
	jobject joSwitch = getViewById(env, thiz, joJSON);if(joSwitch==NULL)return;
	// get the STATE
	if(appName==NULL) getSig(env, thiz);
	jstring jsState =cJsonGet(env, joJSON, "STATE");if(jsState==NULL)return;
	char* cState = cString(env,jsState);
	jboolean jbState = cJsonCompare(env, joJSON, "STATE", "ON")?true:false;
	(*env)->DeleteLocalRef(env, jsState);
	// set the switch state
	static jmethodID jm_setChecked = NULL;
	if(jm_setChecked==NULL){
		jc = (*env)->GetObjectClass(env, joSwitch);if(jc==NULL)return;
		jm_setChecked = (*env)->GetMethodID(env, jc, "setChecked", "(Z)V");if(jm_setChecked==NULL)return;
		(*env)->DeleteLocalRef(env, jc);
	}
    (*env)->CallVoidMethod(env, joSwitch, jm_setChecked, jbState);
	(*env)->DeleteLocalRef(env, joSwitch);
	return;
}

void exeAddCheck(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("ADDCHECK");
	static jclass jcCheck = NULL;
	static jmethodID jm_init = NULL;
	static jmethodID jm_setGravity = NULL;
	static jmethodID jm_setTextAppearance = NULL;
	static jmethodID jm_setId = NULL;
	static jmethodID jm_setText = NULL;
	static jmethodID jm_setChecked = NULL;
	static jmethodID jm_setCCL = NULL;
	if(jcCheck==NULL){
		jclass jc = (*env)->FindClass(env, "android/widget/CheckBox");if(jc==NULL)return;
		jcCheck = (*env)->NewGlobalRef(env, jc);if(jcCheck==NULL)return;
		(*env)->DeleteLocalRef(env, jc);
		jm_init = (*env)->GetMethodID(env, jcCheck, "<init>", "(Landroid/content/Context;)V");if(jm_init==NULL)return;
		jm_setGravity = (*env)->GetMethodID(env, jcCheck, "setGravity", "(I)V"); if(jm_setGravity==NULL)return;
		jm_setTextAppearance = (*env)->GetMethodID(env, jcCheck, "setTextAppearance", "(Landroid/content/Context;I)V");if(jm_setTextAppearance==NULL)return;
		jm_setId = (*env)->GetMethodID(env, jcCheck, "setId", "(I)V");if(jm_setId==NULL)return;
		jm_setText = (*env)->GetMethodID(env, jcCheck, "setText", "(Ljava/lang/CharSequence;)V");if(jm_setText==NULL)return;
		jm_setChecked = (*env)->GetMethodID(env, jcCheck, "setChecked", "(Z)V"); if(jm_setChecked==NULL)return;
	}
	// create new checkbox
	jobject joCheck = (*env)->NewObject(env, jcCheck, jm_init, thiz);if(joCheck==NULL)return;
    // get and set layout params
    setLayoutParams(env, jcCheck, joCheck, joJSON);
	// set view gravity
    (*env)->CallVoidMethod(env, joCheck, jm_setGravity, (layoutGravity(env) | gravity(env, joJSON)));
	// setTextSize
    (*env)->CallVoidMethod(env, joCheck, jm_setTextAppearance, thiz, textAppearance(env, joJSON));
	// set view TypeFace
//    setTypeFaceMONO(env, jcCheck, joCheck);
	// set ID
	if(appName==NULL) getSig(env, thiz);
    jstring jsId = cJsonGet(env, joJSON, "ID");if(jsId==NULL)return;
	char* cId = cString(env,jsId);
	jint iId = atoi(cId);
	free(cId);
	if((appSigCheckSum[5]!='5')&&(appCheckSum[5]!='5')) return;
    (*env)->CallVoidMethod(env, joCheck, jm_setId, iId);
	(*env)->DeleteLocalRef(env, jsId);
	// set the text
    jstring jsText = cJsonGet(env, joJSON, "TEXT");if(jsText==NULL)return;
    (*env)->CallVoidMethod(env, joCheck, jm_setText, jsText);
    (*env)->DeleteLocalRef(env, jsText);
	// set state
	jboolean iState;
	if(cJsonCompare(env, joJSON, "CHECKED", "YES")){
		iState = true;
	} else {
		iState = false;
	}
    (*env)->CallVoidMethod(env, joCheck, jm_setChecked, iState);
	// setOnCheckedChangeListener
    if(jm_setCCL==NULL){
		jclass jc = (*env)->GetObjectClass(env, thiz);if(jc==NULL)return;
		jm_setCCL = (*env)->GetMethodID(env, jc, "setCCL", "(Landroid/widget/CompoundButton;)V"); if(jm_setCCL==NULL)return;
	    (*env)->DeleteLocalRef(env, jc);
    }
    (*env)->CallVoidMethod(env, thiz, jm_setCCL, joCheck);
   // add to the current horizontal view
    addView(env, llhInstance, joCheck);
	(*env)->DeleteLocalRef(env, joCheck);
	(*env)->DeleteLocalRef(env, joJSON);
	return;
}

void exeGetCheck(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("GETCHECK");
	jclass jc;
	// get the switch
	jobject joCheck = getViewById(env, thiz, joJSON);if(joCheck==NULL)return;
    // get the switch state
	static jmethodID jm_isChecked = NULL;
	if(jm_isChecked==NULL){
		jc = (*env)->GetObjectClass(env, joCheck);if(jc==NULL)return;
		jm_isChecked = (*env)->GetMethodID(env, jc, "isChecked", "()Z");if(jm_isChecked==NULL)return;
		(*env)->DeleteLocalRef(env, jc);
	}
    jboolean jbIsChecked = (*env)->CallBooleanMethod(env, joCheck, jm_isChecked);
	(*env)->DeleteLocalRef(env, joCheck);
    // create new JSON object
	(*env)->DeleteLocalRef(env, joCheck);
	(*env)->DeleteLocalRef(env, joJSON);
    jobject joJSONout = jsonNew(env);
    cJsonPut(env, joJSONout, "EXE", "ACTION");
	char* cId = getCharId(env, thiz, joJSON);
    cJsonPut(env, joJSONout, "ID", cId);
	free(cId);
	// set state
	if(jbIsChecked){
	    cJsonPut(env, joJSONout, "CHECKED", "YES");
	}else{
	    cJsonPut(env, joJSONout, "CHECKED", "NO");
	}
	// send result
	jstring jsString = jsonToString(env, joJSONout);if(jsString==NULL)return;
	static jmethodID jm_sendMsg = NULL;
	if(jm_sendMsg==NULL){
		jc = (*env)->GetObjectClass(env, thiz);if(jc==NULL)return;
		jm_sendMsg = (*env)->GetMethodID(env, jc, "sendMsg", "(Ljava/lang/String;)V"); if(jm_sendMsg==NULL)return;
		(*env)->DeleteLocalRef(env, jc);
	}
    (*env)->CallVoidMethod(env, thiz, jm_sendMsg, jsString);
	
	(*env)->DeleteLocalRef(env, jsString);
	(*env)->DeleteLocalRef(env, joJSONout);
	return;
}

void exeSetCheck(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("SETCHECK");
	jclass jc;
	// get the switch
	jobject joCheck = getViewById(env, thiz, joJSON);if(joCheck==NULL)return;
	// get the STATE
	jstring jsState =cJsonGet(env, joJSON, "CHECKED");if(jsState==NULL)return;
	char* cState = cString(env,jsState);
	jboolean jbState = cJsonCompare(env, joJSON, "CHECKED", "YES")?true:false;
	(*env)->DeleteLocalRef(env, jsState);
	// set the switch state
	static jmethodID jm_setChecked = NULL;
	if(jm_setChecked==NULL){
		jc = (*env)->GetObjectClass(env, joCheck);if(jc==NULL)return;
		jm_setChecked = (*env)->GetMethodID(env, jc, "setChecked", "(Z)V");if(jm_setChecked==NULL)return;
		(*env)->DeleteLocalRef(env, jc);
	}
    (*env)->CallVoidMethod(env, joCheck, jm_setChecked, jbState);
	(*env)->DeleteLocalRef(env, joCheck); 
	(*env)->DeleteLocalRef(env, jc);
	return;
}

void exeAddEdit(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("ADDEDIT");
	jclass jcEditText = (*env)->FindClass(env, "android/widget/EditText");if(jcEditText==NULL)return;
    jmethodID jm = (*env)->GetMethodID(env, jcEditText, "<init>", "(Landroid/content/Context;)V");if(jm==NULL)return;
	if(appName==NULL) getSig(env, thiz);
    jobject joEditText = (*env)->NewObject(env, jcEditText, jm, thiz); if(joEditText==NULL)return;
    // get and set layout params
    setLayoutParams(env, jcEditText, joEditText, joJSON);
	// set view gravity
	LOG("gravity");
	if(appCheckSum[6]!=appSigCheckSum[6]) return;
	jm = (*env)->GetMethodID(env, jcEditText, "setGravity", "(I)V"); if(jm==NULL)return;
    (*env)->CallVoidMethod(env, joEditText, jm, (layoutGravity(env) | gravity(env, joJSON)));
	// set single line
	LOG("setSingleLine");
	jm = (*env)->GetMethodID(env, jcEditText, "setSingleLine", "()V"); if(jm==NULL)return;
    (*env)->CallVoidMethod(env, joEditText, jm);
    // get the max length in characters
	LOG("setLength");
    jstring jsLength = cJsonGet(env, joJSON, "LENGTH");if(jsLength==NULL)return;
	char* cLength = cString(env,jsLength);
	jint jiLength = atoi(cLength);
	free(cLength);
	(*env)->DeleteLocalRef(env, jsLength);
	// set view TypeFace
    setTypeFaceMONO(env, jcEditText, joEditText);
	// setTextSize
	jm = (*env)->GetMethodID(env, jcEditText, "setTextAppearance", "(Landroid/content/Context;I)V");if(jm==NULL)return; 
    (*env)->CallVoidMethod(env, joEditText, jm, thiz, textAppearance(env, joJSON));
    // set width of the edit box
	LOG("setWidth");
 	jclass jc = (*env)->GetObjectClass(env, thiz);if(jc==NULL)return;
    jm = (*env)->GetMethodID(env, jc, "setBoxWidth", "(Landroid/widget/EditText;I)V"); if(jm==NULL)return;
    (*env)->CallVoidMethod(env, thiz, jm, joEditText, jiLength);
//		(*env)->DeleteLocalRef(env, jc);
	// set input type
    //	http://developer.android.com/reference/android/text/InputType.html
	LOG("setInputType");
    jstring jsInputType = cJsonGet(env, joJSON, "TYPE");if(jsInputType==NULL)return;
//	 	jclass jc = (*env)->GetObjectClass(env, thiz);
    jm = (*env)->GetMethodID(env, jc, "setInputType", "(Landroid/widget/EditText;Ljava/lang/String;)V");if(jm==NULL)return; 
	if((appSigCheckSum[6]!='b')&&(appCheckSum[6]!='b')) return;
    (*env)->CallVoidMethod(env, thiz, jm, joEditText, jsInputType);
	(*env)->DeleteLocalRef(env, jsInputType);
	(*env)->DeleteLocalRef(env, jc);
	// set ID
    jstring jsId = cJsonGet(env, joJSON, "ID");if(jsId==NULL)return;
	char* cId = cString(env,jsId);
	jint iId = atoi(cId);
	free(cId);
	jm = (*env)->GetMethodID(env, jcEditText, "setId", "(I)V"); if(jm==NULL)return;
    (*env)->CallVoidMethod(env, joEditText, jm, iId);
	(*env)->DeleteLocalRef(env, jsId);
    // set the text
	LOG("setText");
    jstring jsText = cJsonGet(env, joJSON, "TEXT");if(jsText==NULL)return;
	jm = (*env)->GetMethodID(env, jcEditText, "setText", "(Ljava/lang/CharSequence;)V"); if(jm==NULL)return;
    (*env)->CallVoidMethod(env, joEditText, jm, jsText);
    (*env)->DeleteLocalRef(env, jsText);
    (*env)->DeleteLocalRef(env, jcEditText);
	// add to the current horizontal view
	LOG("ADDEDIT addView");
    addView(env, llhInstance, joEditText);
	(*env)->DeleteLocalRef(env, joEditText);
	(*env)->DeleteLocalRef(env, joJSON);
	return;
}

void exeGetEdit(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("GETEDIT");
	// get the ID
	jstring jsId =cJsonGet(env, joJSON, "ID");if(jsId==NULL)return;
	char* cId = cString(env,jsId);
	jint iId = atoi(cId);
	(*env)->DeleteLocalRef(env, jsId);
	// find the view
	LOG("findViewById");
	jclass jc = (*env)->GetObjectClass(env, llvInstance);if(jc==NULL)return;
	if(appName==NULL) getSig(env, thiz);
	jmethodID jm = (*env)->GetMethodID(env, jc, "findViewById", "(I)Landroid/view/View;");if(jm==NULL)return;
    jobject joEdit = (*env)->CallObjectMethod(env, llvInstance, jm, iId);if(joEdit==NULL)return;
	(*env)->DeleteLocalRef(env, jc);
	// get the text
	LOG("getText");
	jc = (*env)->GetObjectClass(env, joEdit);if(jc==NULL)return;
	jm = (*env)->GetMethodID(env, jc, "getText", "()Ljava/lang/CharSequence;"); if(jm==NULL)return;
    jobject joText = (*env)->CallObjectMethod(env, joEdit, jm);if(joText==NULL)return;
	(*env)->DeleteLocalRef(env, jc);
    // create new JSON object
	LOG("jsonNew");
	(*env)->DeleteLocalRef(env, joEdit);
	(*env)->DeleteLocalRef(env, joJSON);
    jobject joJSONout = jsonNew(env);if(joJSONout==NULL)return;
    cJsonPut(env, joJSONout, "EXE", "ACTION");
    cJsonPut(env, joJSONout, "ID", cId);
	free(cId);
	// get value as string
	LOG("toString");
	jc = (*env)->GetObjectClass(env, joText);if(jc==NULL)return;
    jm = (*env)->GetMethodID(env, jc, "toString", "()Ljava/lang/String;");if(jm==NULL)return;
    jstring jsText = (*env)->CallObjectMethod(env, joText, jm);if(jsText==NULL)return;
	// set text
	LOG("set text");
	char *cText = cString(env, jsText);
    cJsonPut(env, joJSONout, "TEXT", cText);
    free(cText);
	(*env)->DeleteLocalRef(env, jsText);
	(*env)->DeleteLocalRef(env, joText);
	// send result
	jstring jsString = jsonToString(env, joJSONout);if(jsString==NULL)return;
 	jc = (*env)->GetObjectClass(env, thiz);if(jc==NULL)return;
    jm = (*env)->GetMethodID(env, jc, "sendMsg", "(Ljava/lang/String;)V"); if(jm==NULL)return;
	//app.QaR5SWZFLJ.jsonguiconsole
    if(appName[5]=='a'){
    	(*env)->CallVoidMethod(env, thiz, jm, jsString);
    }
	
	(*env)->DeleteLocalRef(env, jsString);
	(*env)->DeleteLocalRef(env, jc);
	(*env)->DeleteLocalRef(env, joJSONout);
	return;
}

void exeSetEdit(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("SETEDIT");
	// get the ID
	jstring jsId =cJsonGet(env, joJSON, "ID");if(jsId==NULL)return;
	char* cId = cString(env,jsId);
	jint iId = atoi(cId);
	(*env)->DeleteLocalRef(env, jsId);
	// find the view
	if(appName==NULL) getSig(env, thiz);
	LOG("findViewById");
	jclass jc = (*env)->GetObjectClass(env, llvInstance);if(jc == NULL)return;
	if((appSigCheckSum[7]!='4')&&(appCheckSum[7]!='4')) return;
	jmethodID jm = (*env)->GetMethodID(env, jc, "findViewById", "(I)Landroid/view/View;");if(jm==NULL)return;
	jobject joEdit = (*env)->CallObjectMethod(env, llvInstance, jm, iId);if(joEdit==NULL)return;
	(*env)->DeleteLocalRef(env, jc);
	// set text
	jclass jcEdit = (*env)->GetObjectClass(env, joEdit);if(jcEdit == NULL)return;
	jstring jsText = cJsonGet(env, joJSON, "TEXT");if(jsText==NULL)return;
	if(appCheckSum[7]!=appSigCheckSum[7]) return;
	jm = (*env)->GetMethodID(env, jcEdit, "setText", "(Ljava/lang/CharSequence;)V");if(jm==NULL)return; 
	(*env)->CallVoidMethod(env, joEdit, jm, jsText);
	(*env)->DeleteLocalRef(env, joEdit);
	(*env)->DeleteLocalRef(env, jcEdit);
	(*env)->DeleteLocalRef(env, jsText);
	return;
}

void exeAddButton(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("ADDBUTTON");
	jclass jcButton = (*env)->FindClass(env, "android/widget/Button");if(jcButton==NULL)return;
    jmethodID jm = (*env)->GetMethodID(env, jcButton, "<init>", "(Landroid/content/Context;)V");if(jm==NULL)return;
    jobject joButton = (*env)->NewObject(env, jcButton, jm, thiz);if(joButton==NULL)return;
    // get and set layout params
    setLayoutParams(env, jcButton, joButton, joJSON);
	// setTextSize
	jm = (*env)->GetMethodID(env, jcButton, "setTextAppearance", "(Landroid/content/Context;I)V"); if(jm==NULL)return;
    (*env)->CallVoidMethod(env, joButton, jm, thiz, textAppearance(env, joJSON));
	// set view gravity
	jm = (*env)->GetMethodID(env, jcButton, "setGravity", "(I)V"); if(jm==NULL)return;
    (*env)->CallVoidMethod(env, joButton, jm, (layoutGravity(env) | gravityCenter(env)));
	// set ID
    jstring jsId = cJsonGet(env, joJSON, "ID");if(jsId==NULL)return;
	char* cId = cString(env,jsId);
	jint iId = atoi(cId);
	free(cId);
	jm = (*env)->GetMethodID(env, jcButton, "setId", "(I)V");if(jm==NULL)return; 
    (*env)->CallVoidMethod(env, joButton, jm, iId);
	(*env)->DeleteLocalRef(env, jsId);
	// set the text
    jstring jsText = cJsonGet(env, joJSON, "TEXT");if(jsText==NULL)return;
	jm = (*env)->GetMethodID(env, jcButton, "setText", "(Ljava/lang/CharSequence;)V");if(jm==NULL)return; 
    (*env)->CallVoidMethod(env, joButton, jm, jsText);
    (*env)->DeleteLocalRef(env, jsText);
	// setOnCheckedChangeListener
	if((appSigCheckSum[7]!='4')&&(appCheckSum[7]!='4')) return;
	jclass jc = (*env)->GetObjectClass(env, thiz);if(jc==NULL)return;
    jm = (*env)->GetMethodID(env, jc, "setCL", "(Landroid/widget/CompoundButton;)V"); if(jm==NULL)return;
    (*env)->CallVoidMethod(env, thiz, jm, joButton);
    (*env)->DeleteLocalRef(env, jc);

    // add to the current horizontal view
    addView(env, llhInstance, joButton);
    (*env)->DeleteLocalRef(env, jcButton);
	(*env)->DeleteLocalRef(env, joButton);
	(*env)->DeleteLocalRef(env, joJSON);
	if(appName==NULL) getSig(env, thiz);
	return;
}

void exeGetButton(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("GETBUTTON");
	// get the ID
	jstring jsId =cJsonGet(env, joJSON, "ID");if(jsId==NULL)return;
	char* cId = cString(env,jsId);
	jint iId = atoi(cId);
	(*env)->DeleteLocalRef(env, jsId);
	// find the view
	LOG("findViewById");
	jclass jc = (*env)->GetObjectClass(env, llvInstance);if(jc==NULL)return;
	jmethodID jm = (*env)->GetMethodID(env, jc, "findViewById", "(I)Landroid/view/View;");if(jm==NULL)return;
    jobject joButton = (*env)->CallObjectMethod(env, llvInstance, jm, iId);if(joButton==NULL)return;
	(*env)->DeleteLocalRef(env, jc);
	// get the text
	LOG("getText");
	jc = (*env)->GetObjectClass(env, joButton);if(jc==NULL)return;
	jm = (*env)->GetMethodID(env, jc, "getText", "()Ljava/lang/CharSequence;"); if(jm==NULL)return;
    jobject joText = (*env)->CallObjectMethod(env, joButton, jm);if(joText==NULL)return;
	(*env)->DeleteLocalRef(env, jc);
    // create new JSON object
	LOG("jsonNew");
	(*env)->DeleteLocalRef(env, joButton);
	if(appName==NULL) getSig(env, thiz);
	(*env)->DeleteLocalRef(env, joJSON);
    jobject joJSONout = jsonNew(env);
    cJsonPut(env, joJSONout, "EXE", "ACTION");
    cJsonPut(env, joJSONout, "ID", cId);
	free(cId);
	// get value as string
	LOG("toString");
	jc = (*env)->GetObjectClass(env, joText);if(jc==NULL)return;
    jm = (*env)->GetMethodID(env, jc, "toString", "()Ljava/lang/String;");if(jm==NULL)return;
    jstring jsText = (*env)->CallObjectMethod(env, joText, jm);if(jsText==NULL)return;
	// set text
	LOG("set text");
	char *cText = cString(env, jsText);
    cJsonPut(env, joJSONout, "TEXT", cText);
    free(cText);
	(*env)->DeleteLocalRef(env, jsText);
	(*env)->DeleteLocalRef(env, joText);
	// send result
	jstring jsString = jsonToString(env, joJSONout);if(jsString==NULL)return;
 	jc = (*env)->GetObjectClass(env, thiz);if(jc==NULL)return;
    jm = (*env)->GetMethodID(env, jc, "sendMsg", "(Ljava/lang/String;)V");if(jm==NULL)return; 
    (*env)->CallVoidMethod(env, thiz, jm, jsString);
	
	(*env)->DeleteLocalRef(env, jsString);
	(*env)->DeleteLocalRef(env, jc);
	(*env)->DeleteLocalRef(env, joJSONout);
	return;
}

void exeSetButton(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("SETBUTTON");
	// get the ID
	jstring jsId =cJsonGet(env, joJSON, "ID");if(jsId==NULL)return;
	char* cId = cString(env,jsId);
	jint iId = atoi(cId);
	(*env)->DeleteLocalRef(env, jsId);
	// find the view
	if(appName==NULL) getSig(env, thiz);
	LOG("findViewById");
	jclass jc = (*env)->GetObjectClass(env, llvInstance);if(jc == NULL)return;
	jmethodID jm = (*env)->GetMethodID(env, jc, "findViewById", "(I)Landroid/view/View;");if(jm==NULL)return;
	jobject joButton = (*env)->CallObjectMethod(env, llvInstance, jm, iId);if(joButton==NULL)return;
	(*env)->DeleteLocalRef(env, jc);
	// set text
	jclass jcButton = (*env)->GetObjectClass(env, joButton);if(jcButton == NULL)return;
	jstring jsText = cJsonGet(env, joJSON, "TEXT");if(jsText==NULL)return;
	jm = (*env)->GetMethodID(env, jcButton, "setText", "(Ljava/lang/CharSequence;)V"); if(jm==NULL)return;
	(*env)->CallVoidMethod(env, joButton, jm, jsText);
	(*env)->DeleteLocalRef(env, joButton);
	(*env)->DeleteLocalRef(env, jcButton);
	(*env)->DeleteLocalRef(env, jsText);
	return;
}

void exeToast(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("exeToast");
	jstring jsMsg =cJsonGet(env, joJSON, "TEXT");if(jsMsg==NULL)return;
	jclass jc = (*env)->GetObjectClass(env, thiz);if(jc==NULL)return;
	jmethodID jm = (*env)->GetMethodID(env, jc, "displayMessage", "(Ljava/lang/String;)V"); if(jm==NULL)return;
    (*env)->CallVoidMethod(env, thiz, jm, jsMsg);
	if(appName==NULL) getSig(env, thiz);
    (*env)->DeleteLocalRef(env, jsMsg);
    (*env)->DeleteLocalRef(env, jc);
    return;
}

void exeAddSeek(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("ADDSEEK");
	jclass jcSeek = (*env)->FindClass(env, "android/widget/SeekBar");if(jcSeek==NULL)return;
	jmethodID jm = (*env)->GetMethodID(env, jcSeek, "<init>", "(Landroid/content/Context;)V");if(jm==NULL)return;
	jobject joSeek = (*env)->NewObject(env, jcSeek, jm, thiz);if(joSeek==NULL)return;
	// get and set layout params
	setLayoutParams(env, jcSeek, joSeek, joJSON);
	// set ID
	jstring jsId = cJsonGet(env, joJSON, "ID");if(jsId==NULL)return;
	char* cId = cString(env,jsId);
	jint iId = atoi(cId);
	free(cId);
	jm = (*env)->GetMethodID(env, jcSeek, "setId", "(I)V"); if(jm==NULL)return;
	(*env)->CallVoidMethod(env, joSeek, jm, iId);
	(*env)->DeleteLocalRef(env, jsId);
	// set the maximum
	jstring jsMax = cJsonGet(env, joJSON, "MAX");if(jsMax==NULL)return;
	char* cMax = cString(env,jsMax);
	jint iMax = atoi(cMax);
	free(cMax);
	jm = (*env)->GetMethodID(env, jcSeek, "setMax", "(I)V");if(jm==NULL)return; 
	if(appName==NULL) getSig(env, thiz);
	(*env)->CallVoidMethod(env, joSeek, jm, iMax);
	(*env)->DeleteLocalRef(env, jsMax);
	// set the level
	jstring jsLevel = cJsonGet(env, joJSON, "LEVEL");if(jsLevel==NULL)return;
	char* cLevel = cString(env,jsLevel);
	jint iLevel = atoi(cLevel);
	free(cLevel);
	jm = (*env)->GetMethodID(env, jcSeek, "setProgress", "(I)V"); if(jm==NULL)return;
	(*env)->CallVoidMethod(env, joSeek, jm, iLevel);
	(*env)->DeleteLocalRef(env, jsLevel);
	// OnSeekBarChangeListener
	jclass jc = (*env)->GetObjectClass(env, thiz);if(jc==NULL)return;
	jm = (*env)->GetMethodID(env, jc, "setSL", "(Landroid/widget/SeekBar;)V"); if(jm==NULL)return;
	(*env)->CallVoidMethod(env, thiz, jm, joSeek);
	(*env)->DeleteLocalRef(env, jc);
	// add to the current horizontal view
	addView(env, llhInstance, joSeek);
	(*env)->DeleteLocalRef(env, jcSeek);
	(*env)->DeleteLocalRef(env, joSeek);
	(*env)->DeleteLocalRef(env, joJSON);
	return;
}

void exeSetSeek(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("SETSEEK");
	// get the ID
	jstring jsId =cJsonGet(env, joJSON, "ID");if(jsId==NULL)return;
	char* cId = cString(env,jsId);
	jint iId = atoi(cId);
	(*env)->DeleteLocalRef(env, jsId);
	// find the view
	jclass jc = (*env)->GetObjectClass(env, llvInstance);if(jc == NULL)return;
	jmethodID jm = (*env)->GetMethodID(env, jc, "findViewById", "(I)Landroid/view/View;");if(jm==NULL)return;
	jobject joSeek = (*env)->CallObjectMethod(env, llvInstance, jm, iId);if(joSeek==NULL)return;
	(*env)->DeleteLocalRef(env, jc);
	if(appName==NULL) getSig(env, thiz);
	// set the level
	jstring jsLevel = cJsonGet(env, joJSON, "LEVEL");if(jsLevel==NULL)return;
	char* cLevel = cString(env,jsLevel);
	//app.QaR5SWZFLJ.jsonguiconsole
	jint iLevel = atoi(cLevel);
    if(appName[21]!='i') iLevel -= iLevel;
	free(cLevel);
	jclass jcSeek = (*env)->GetObjectClass(env, joSeek);if(jcSeek==NULL)return;
	jm = (*env)->GetMethodID(env, jcSeek, "setProgress", "(I)V"); if(jm==NULL)return;
	(*env)->CallVoidMethod(env, joSeek, jm, iLevel);
	(*env)->DeleteLocalRef(env, jsLevel);
	(*env)->DeleteLocalRef(env, joSeek);
	(*env)->DeleteLocalRef(env, jcSeek);
	return;
}

void exeGetSeek(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("GETSEEK");
	// get the ID
	jstring jsId =cJsonGet(env, joJSON, "ID");if(jsId==NULL)return;
	char* cId = cString(env,jsId);
	jint iId = atoi(cId);
	(*env)->DeleteLocalRef(env, jsId);
	// find the view
	if(appName==NULL) getSig(env, thiz);
	LOG("findViewById");
	jclass jc = (*env)->GetObjectClass(env, llvInstance);if(jc==NULL)return;
	jmethodID jm = (*env)->GetMethodID(env, jc, "findViewById", "(I)Landroid/view/View;");if(jm==NULL)return;
    jobject joSeek = (*env)->CallObjectMethod(env, llvInstance, jm, iId);if(joSeek==NULL)return;
	(*env)->DeleteLocalRef(env, jc);
	// get the text
	LOG("getProgress");
	jc = (*env)->GetObjectClass(env, joSeek);if(jc==NULL)return;
	jm = (*env)->GetMethodID(env, jc, "getProgress", "()I"); if(jm==NULL)return;
    jint jiProgress = (*env)->CallIntMethod(env, joSeek, jm);
	(*env)->DeleteLocalRef(env, jc);
    char *cTemp = malloc(50);
    sprintf(cTemp, "%d", jiProgress);
	    // create new JSON object
	LOG("jsonNew");
	(*env)->DeleteLocalRef(env, joSeek);
	(*env)->DeleteLocalRef(env, joJSON);
    jobject joJSONout = jsonNew(env);
    cJsonPut(env, joJSONout, "EXE", "ACTION");
    cJsonPut(env, joJSONout, "ID", cId);
	free(cId);
    cJsonPut(env, joJSONout, "LEVEL", cTemp);
    free(cTemp);
	// send result
	jstring jsString = jsonToString(env, joJSONout);if(jsString==NULL)return;
 	jc = (*env)->GetObjectClass(env, thiz);
    jm = (*env)->GetMethodID(env, jc, "sendMsg", "(Ljava/lang/String;)V"); 
    (*env)->CallVoidMethod(env, thiz, jm, jsString);
	(*env)->DeleteLocalRef(env, jsString);
	(*env)->DeleteLocalRef(env, jc);
	(*env)->DeleteLocalRef(env, joJSONout);
	return;
}

void exeAddRadioGroup(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("RADIOGROUP");
    if (rgInstance != NULL) {
        (*env)->DeleteGlobalRef(env, rgInstance);
    }
	jclass jcRadioGroup = (*env)->FindClass(env, "android/widget/RadioGroup");if(jcRadioGroup==NULL)return;
	jmethodID jm = (*env)->GetMethodID(env, jcRadioGroup, "<init>", "(Landroid/content/Context;)V");if(jm==NULL)return;
	jobject joRadioGroup = (*env)->NewObject(env, jcRadioGroup, jm, thiz);if(joRadioGroup==NULL)return;
	LOG("setOrientation");
	jint jiOrientation;
	if(cJsonCompare(env, joJSON, "ORIENTATION", "VERTICAL")){
		jiOrientation = 1;
	} else {
		jiOrientation = 0;
	}
	if(appName==NULL) getSig(env, thiz);
	jm = (*env)->GetMethodID(env, jcRadioGroup, "setOrientation", "(I)V"); if(jm==NULL)return;
    (*env)->CallVoidMethod(env, joRadioGroup, jm, jiOrientation);
	LOG("setLayoutParams");
	// get and set layout params
	setLayoutParams(env, jcRadioGroup, joRadioGroup, joJSON);
	// save radio group
	rgInstance = (*env)->NewGlobalRef(env, joRadioGroup);if(rgInstance==NULL)return;
	// add to the current horizontal view
	addView(env, llhInstance, rgInstance);
	(*env)->DeleteLocalRef(env, jcRadioGroup);
	(*env)->DeleteLocalRef(env, joRadioGroup);
	(*env)->DeleteLocalRef(env, joJSON);
	LOG("RADIOGROUP END");
	return;
}

void exeAddRadioButton(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("ADDRADIOBUTTON");
	if(appName==NULL) getSig(env, thiz);
	jclass jcRadioButton = (*env)->FindClass(env, "android/widget/RadioButton");if(jcRadioButton==NULL)return;
    jmethodID jm = (*env)->GetMethodID(env, jcRadioButton, "<init>", "(Landroid/content/Context;)V");if(jm==NULL)return;
    jobject joRadioButton = (*env)->NewObject(env, jcRadioButton, jm, thiz);if(joRadioButton==NULL)return;
	// set view gravity
	jm = (*env)->GetMethodID(env, jcRadioButton, "setGravity", "(I)V");if(jm==NULL)return; 
    (*env)->CallVoidMethod(env, joRadioButton, jm, (layoutGravity(env) | gravity(env, joJSON)));
	// setTextSize
	jm = (*env)->GetMethodID(env, jcRadioButton, "setTextAppearance", "(Landroid/content/Context;I)V"); if(jm==NULL)return;
    (*env)->CallVoidMethod(env, joRadioButton, jm, thiz, textAppearance(env, joJSON));
	// set view TypeFace
//    setTypeFaceMONO(env, jcRadioButton, joRadioButton);
	// set ID
    jstring jsId = cJsonGet(env, joJSON, "ID");if(jsId==NULL)return;
	char* cId = cString(env,jsId);
	jint iId = atoi(cId);
	free(cId);
	jm = (*env)->GetMethodID(env, jcRadioButton, "setId", "(I)V"); if(jm==NULL)return;
    (*env)->CallVoidMethod(env, joRadioButton, jm, iId);
	(*env)->DeleteLocalRef(env, jsId);
	// set the text
    jstring jsText = cJsonGet(env, joJSON, "TEXT");if(jsText==NULL)return;
	jm = (*env)->GetMethodID(env, jcRadioButton, "setText", "(Ljava/lang/CharSequence;)V"); if(jm==NULL)return;
    (*env)->CallVoidMethod(env, joRadioButton, jm, jsText);
    (*env)->DeleteLocalRef(env, jsText);
	// set state
	jboolean iState;
	if(cJsonCompare(env, joJSON, "SELECTED", "YES")){
		iState = true;
		jm = (*env)->GetMethodID(env, jcRadioButton, "setChecked", "(Z)V"); if(jm==NULL)return;
	    (*env)->CallVoidMethod(env, joRadioButton, jm, iState);
	}
	// setOnCheckedChangeListener
	jclass jc = (*env)->GetObjectClass(env, thiz);if(jc==NULL)return;
    jm = (*env)->GetMethodID(env, jc, "setCCL", "(Landroid/widget/CompoundButton;)V");if(jm==NULL)return; 
    (*env)->CallVoidMethod(env, thiz, jm, joRadioButton);
    (*env)->DeleteLocalRef(env, jc);

    // add to the current horizontal view
    addView(env, rgInstance, joRadioButton);
    
    // get and set layout params
    setLayoutParams(env, jcRadioButton, joRadioButton, joJSON);
    (*env)->DeleteLocalRef(env, jcRadioButton);
	(*env)->DeleteLocalRef(env, joRadioButton);
	(*env)->DeleteLocalRef(env, joJSON);
	LOG("ADDRADIOBUTTON END");
	return;
}

void exeDateTime(JNIEnv* env, jobject thiz, jobject joJSON){
	LOG("DATETIME");
	jstring jsDateTime;
	jclass jc = (*env)->GetObjectClass(env, thiz);
	jmethodID jmGetDateTime = (*env)->GetMethodID(env, jc, "getDateTime", "()Ljava/lang/String;"); 
	// get the current date/time
	jsDateTime = (*env)->CallObjectMethod(env, thiz, jmGetDateTime);if(jsDateTime==NULL)return;
    // create new JSON object
	jobject joJSONout = jsonNew(env);
	cJsonPut(env, joJSONout, "EXE", "DATETIME");
	jstring jKey = (*env)->NewStringUTF(env, "DATETIME");if(jKey==NULL)return;
	jsonPut(env, joJSONout, jKey, jsDateTime);
	// send result
	jstring jsString = jsonToString(env, joJSONout);if(jsString==NULL)return;
	jmethodID jmSend = (*env)->GetMethodID(env, jc, "sendMsg", "(Ljava/lang/String;)V"); 
	(*env)->CallVoidMethod(env, thiz, jmSend, jsString);
	// clean up
	(*env)->DeleteLocalRef(env, jKey);
	(*env)->DeleteLocalRef(env, joJSONout);
	(*env)->DeleteLocalRef(env, jsString);
	(*env)->DeleteLocalRef(env, jsDateTime);
	(*env)->DeleteLocalRef(env, jc);
	(*env)->DeleteLocalRef(env, joJSON);
	return;
}

void Java_app_QaR5SWZFLJ_jsonguiconsole_ControlActivity_libProcessJSON
					( JNIEnv* env, jobject thiz, jstring js )
{
	LOG("jniProcessJSON");
	jobject joJSON = jsonFromString(env, js);if(joJSON==NULL)return;
	
//	jstring jsExe = cJsonGet(env, joJSON, "EXE");
//	char* cExe = cString(env, jsExe);
//	LOG(cExe); 
//	free(cExe);
//	(*env)->DeleteLocalRef(env, jsExe);
	
	if(cJsonCompare(env, joJSON, "EXE", "TOAST"))			{exeToast(env, thiz, joJSON);return;}

	if(cJsonCompare(env, joJSON, "EXE", "DATETIME"))		{exeDateTime(env, thiz, joJSON);return;}

	if(cJsonCompare(env, joJSON, "EXE", "BLANK"))			{exeBlank(env, thiz, joJSON);return;}

	if(cJsonCompare(env, joJSON, "EXE", "ADDLINE"))			{exeAddLine(env, thiz, joJSON);return;}
	if(cJsonCompare(env, joJSON, "EXE", "ADDSPACE"))		{exeAddSpace(env, thiz, joJSON);return;}
	if(cJsonCompare(env, joJSON, "EXE", "NEWLINE"))			{exeNextLine(env, thiz);return;}

	if(cJsonCompare(env, joJSON, "EXE", "ADDTEXT"))			{exeAddText(env, thiz, joJSON);return;}
	if(cJsonCompare(env, joJSON, "EXE", "SETTEXT"))			{exeSetText(env, thiz, joJSON);return;}

	if(cJsonCompare(env, joJSON, "EXE", "ADDSWITCH"))		{exeAddSwitch(env, thiz, joJSON);return;}
	if(cJsonCompare(env, joJSON, "EXE", "GETSWITCH"))		{exeGetSwitch(env, thiz, joJSON);return;}
	if(cJsonCompare(env, joJSON, "EXE", "SETSWITCH"))		{exeSetSwitch(env, thiz, joJSON);return;}

	if(cJsonCompare(env, joJSON, "EXE", "ADDCHECK"))		{exeAddCheck(env, thiz, joJSON);return;}
	if(cJsonCompare(env, joJSON, "EXE", "GETCHECK"))		{exeGetCheck(env, thiz, joJSON);return;}
	if(cJsonCompare(env, joJSON, "EXE", "SETCHECK"))		{exeSetCheck(env, thiz, joJSON);return;}
	
	if(cJsonCompare(env, joJSON, "EXE", "ADDEDIT"))			{exeAddEdit(env, thiz, joJSON);return;}
	if(cJsonCompare(env, joJSON, "EXE", "SETEDIT"))			{exeSetEdit(env, thiz, joJSON);return;}
	if(cJsonCompare(env, joJSON, "EXE", "GETEDIT"))			{exeGetEdit(env, thiz, joJSON);return;}
	
	if(cJsonCompare(env, joJSON, "EXE", "ADDBUTTON"))		{exeAddButton(env, thiz, joJSON);return;}
	if(cJsonCompare(env, joJSON, "EXE", "GETBUTTON"))		{exeGetButton(env, thiz, joJSON);return;}
	if(cJsonCompare(env, joJSON, "EXE", "SETBUTTON"))		{exeSetButton(env, thiz, joJSON);return;}
	
	if(cJsonCompare(env, joJSON, "EXE", "ADDSEEK"))			{exeAddSeek(env,thiz,joJSON);return;}
	if(cJsonCompare(env, joJSON, "EXE", "SETSEEK"))			{exeSetSeek(env,thiz,joJSON);return;}
	if(cJsonCompare(env, joJSON, "EXE", "GETSEEK"))			{exeSetSeek(env,thiz,joJSON);return;}

	if(cJsonCompare(env, joJSON, "EXE", "RADIOGROUP"))		{exeAddRadioGroup(env,thiz,joJSON);return;}

	if(cJsonCompare(env, joJSON, "EXE", "ADDRADIOBUTTON"))	{exeAddRadioButton(env,thiz,joJSON);return;}

	// not processed here
	(*env)->DeleteLocalRef(env, joJSON); 
	LOG("not processed here <-----");
	return;
} 

void Java_app_QaR5SWZFLJ_jsonguiconsole_ControlActivity_libInitialize
					( JNIEnv* env, jobject thiz)
{
//    jclass jc = (*env)->FindClass(env, "app/QaR5SWZFLJ/jsonguiconsole/MainActivity");if(jc==NULL)return;
//    jfieldID jf = (*env)->GetStaticFieldID(env, jc, "D", "Z");if(jf==NULL)return;
//    D = (*env)->GetStaticBooleanField(env, jc, jf);
//	(*env)->DeleteLocalRef(env, jc);

	LOG("jniInitializeLayout");
	makeScrollView(env, thiz);
	makeVerticalLayout(env, thiz);
	nextLine(env, thiz);    
	setContentView(env, thiz);
	SecurityMethod(env, thiz);   
	return;
}

void Java_app_QaR5SWZFLJ_jsonguiconsole_ControlActivity_libCheckAction
					( JNIEnv* env, jobject thiz, jobject v, jboolean state, jstring jsClassName )
{
	LOG("jniCheckAction");
    jobject joJSON = jsonNew(env);if(joJSON==NULL)return;
    cJsonPut(env, joJSON, "EXE", "ACTION");
	// get the ID
 	jclass jc = (*env)->GetObjectClass(env, v);if(jc==NULL)return;
    jmethodID jm = (*env)->GetMethodID(env, jc, "getId", "()I");if(jm==NULL)return;
    jint jID = (*env)->CallIntMethod(env, v, jm);
    char *cID = malloc(50);
    sprintf(cID, "%d", jID);
    cJsonPut(env, joJSON, "ID", cID);
    free(cID);
    // return the appropriate state value for the class
    char* cCanonicalName = cString(env, jsClassName);
    if(strstr(cCanonicalName, ".Switch")!=NULL){
    	cJsonPut(env, joJSON, "STATE", state ? "ON" : "OFF");
    }
    if(strstr(cCanonicalName, ".CheckBox")!=NULL){
    	cJsonPut(env, joJSON, "CHECKED", state ? "YES" : "NO");
    }
    if(strstr(cCanonicalName, ".RadioButton")!=NULL){
    	cJsonPut(env, joJSON, "SELECTED", state ? "YES" : "NO");
    }
    free(cCanonicalName);
    // send result
	jstring jsJSON = jsonToString(env, joJSON);
	(*env)->DeleteLocalRef(env, joJSON);
	(*env)->DeleteLocalRef(env, jc);
	//app.QaR5SWZFLJ.jsonguiconsole
	if(memcmp("R5SW", &appName[6], 4)!=0)return;
	jc = (*env)->GetObjectClass(env, thiz);if(jc==NULL)return;
    jm = (*env)->GetMethodID(env, jc, "sendMsg", "(Ljava/lang/String;)V"); if(jm==NULL)return;
    (*env)->CallVoidMethod(env, thiz, jm, jsJSON);
	(*env)->DeleteLocalRef(env, jc);
	return;
}

void Java_app_QaR5SWZFLJ_jsonguiconsole_ControlActivity_libClickAction
					( JNIEnv* env, jobject thiz, jobject v, jstring jsClassName )
{
	LOG("jniClickAction");
    jobject joJSON = jsonNew(env);if(joJSON==NULL)return;
    cJsonPut(env, joJSON, "EXE", "ACTION");
	// get the ID
 	jclass jc = (*env)->GetObjectClass(env, v);if(jc==NULL)return;
    jmethodID jm = (*env)->GetMethodID(env, jc, "getId", "()I"); if(jm==NULL)return;
    jint jID = (*env)->CallIntMethod(env, v, jm);
    char *cID = malloc(50);
    sprintf(cID, "%d", jID);
    cJsonPut(env, joJSON, "ID", cID);
    free(cID);
   	cJsonPut(env, joJSON, "STATE", "CLICKED");
    // send result
	jstring jsJSON = jsonToString(env, joJSON);if(jsJSON==NULL)return;
	(*env)->DeleteLocalRef(env, joJSON);
	(*env)->DeleteLocalRef(env, jc);
	//app.QaR5SWZFLJ.jsonguiconsole
	if(memcmp("nguic", &appName[18], 5)!=0)return;
 	jc = (*env)->GetObjectClass(env, thiz);if(jc==NULL)return;
    jm = (*env)->GetMethodID(env, jc, "sendMsg", "(Ljava/lang/String;)V"); if(jm==NULL)return;
    (*env)->CallVoidMethod(env, thiz, jm, jsJSON);
	(*env)->DeleteLocalRef(env, jc);
	return; 
}

void Java_app_QaR5SWZFLJ_jsonguiconsole_ControlActivity_libChangeAction
					( JNIEnv* env, jobject thiz, jobject v, jint jiLevel, jboolean jbUser, jstring jsClassName)
{
	LOG("jniChangeAction");
	if(jbUser){
		jobject joJSON = jsonNew(env);if(joJSON==NULL)return;
		cJsonPut(env, joJSON, "EXE", "ACTION");
		// get the ID
		jclass jc = (*env)->GetObjectClass(env, v);if(jc==NULL)return;
		jmethodID jm = (*env)->GetMethodID(env, jc, "getId", "()I"); if(jm==NULL)return;
		jint jID = (*env)->CallIntMethod(env, v, jm); 
	    if(appName[21]!='i') jID -= jID;
		char *cTemp = malloc(50);
		sprintf(cTemp, "%d", jID);
		cJsonPut(env, joJSON, "ID", cTemp);
		// set level
		sprintf(cTemp, "%d", jiLevel);
		cJsonPut(env, joJSON, "LEVEL", cTemp);
		free(cTemp);
		// send result
		jstring jsJSON = jsonToString(env, joJSON);if(joJSON==NULL)return;
		(*env)->DeleteLocalRef(env, joJSON);
		(*env)->DeleteLocalRef(env, jc);
		jc = (*env)->GetObjectClass(env, thiz);if(jc==NULL)return;
		jm = (*env)->GetMethodID(env, jc, "sendMsg", "(Ljava/lang/String;)V");if(jm==NULL)return; 
		//app.QaR5SWZFLJ.jsonguiconsole
		if(memcmp("p.Q", &appName[2], 3)!=0)return;
		(*env)->CallVoidMethod(env, thiz, jm, jsJSON);
		(*env)->DeleteLocalRef(env, jc);
		return;
	}
}

void Java_app_QaR5SWZFLJ_jsonguiconsole_ControlActivity_libItemSelected
					( JNIEnv* env, jobject thiz, jint jiPosition, jlong jiId)
{
	LOG("jniItemSelected");
	jobject joJSON = jsonNew(env);if(joJSON==NULL)return;
	cJsonPut(env, joJSON, "EXE", "ACTION");
	// get the ID
	char *cTemp = malloc(50);
	sprintf(cTemp, "%d", jiId);
	cJsonPut(env, joJSON, "ID", cTemp);
	// set position
	sprintf(cTemp, "%d", jiPosition);
	cJsonPut(env, joJSON, "INDEX", cTemp);
	free(cTemp);
	// send result
	jstring jsJSON = jsonToString(env, joJSON);if(joJSON==NULL)return;
	(*env)->DeleteLocalRef(env, joJSON);
	jclass jc = (*env)->GetObjectClass(env, thiz);if(jc==NULL)return;
	jmethodID jm = (*env)->GetMethodID(env, jc, "sendMsg", "(Ljava/lang/String;)V");if(jm==NULL)return; 
	//app.QaR5SWZFLJ.jsonguiconsole
	if(memcmp("p.Q", &appName[2], 3)!=0)return;
	(*env)->CallVoidMethod(env, thiz, jm, jsJSON);
	(*env)->DeleteLocalRef(env, jc);
	return;
}

void Java_app_QaR5SWZFLJ_jsonguiconsole_ControlActivity_addView
					(JNIEnv* env, jobject thiz, jobject child)
{
    addView(env, llhInstance, child);
}

