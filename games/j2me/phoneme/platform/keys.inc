#include <kni.h>

KNIEXPORT KNI_RETURNTYPE_INT
Java_javax_microedition_lcdui_CanvasLFImpl_ipodMapKey(void)
{
    jint code = KNI_GetParameterAsInt(1);
    jint key;
    KNI_StartHandles(1);
    KNI_DeclareHandle(type);
    if (code == -201 || code == -202) {
        /* Block Breaker screen 14 dispatches input to the paddle. */
        int playing = 0;
        KNI_FindClass("i", type);
        if (!KNI_IsNullHandle(type)) {
            jfieldID field = KNI_GetStaticFieldID(type, "ba", "I");
            if (field) playing = KNI_GetStaticIntField(type, field) == 14;
        }
        key = code == -201 ? (playing ? -3 : -1) : (playing ? -4 : -2);
    } else {
        /* Micro.b selects the Gravity Defied menus. */
        int menu = 1;
        KNI_FindClass("Micro", type);
        if (!KNI_IsNullHandle(type)) {
            jfieldID field = KNI_GetStaticFieldID(type, "b", "Z");
            if (field) menu = KNI_GetStaticBooleanField(type, field);
        }
        key = code == -203 ? (menu ? '5' : '2') : (menu ? -7 : -6);
    }
    KNI_EndHandles();
    KNI_ReturnInt(key);
}
