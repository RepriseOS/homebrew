extern int ipod_image_block_min_bytes(void);
extern void *ipod_image_block_alloc(unsigned bytes);
extern void ipod_image_block_free(void *block);

KNIEXPORT KNI_RETURNTYPE_INT
KNIDECL(javax_microedition_lcdui_ImageData_getImageBlockMinBytes) {
    KNI_ReturnInt(ipod_image_block_min_bytes());
}

KNIEXPORT KNI_RETURNTYPE_INT
KNIDECL(javax_microedition_lcdui_ImageData_copyToGameBlock) {
    unsigned char *block;
    int pixels, alpha;
    KNI_StartHandles(2);
    KNI_DeclareHandle(rgbData);
    KNI_DeclareHandle(alphaData);
    KNI_GetParameterAsObject(1, rgbData);
    KNI_GetParameterAsObject(2, alphaData);
    pixels = KNI_GetArrayLength(rgbData);
    alpha = KNI_IsNullHandle(alphaData) ? 0 : KNI_GetArrayLength(alphaData);
    block = ipod_image_block_alloc((unsigned)pixels + (unsigned)alpha);
    if (block) {
        KNI_GetRawArrayRegion(rgbData, 0, pixels, (jbyte *)block);
        if (alpha) KNI_GetRawArrayRegion(alphaData, 0, alpha, (jbyte *)(block + pixels));
    }
    KNI_EndHandles();
    KNI_ReturnInt((jint)block);
}

KNIEXPORT KNI_RETURNTYPE_VOID
KNIDECL(javax_microedition_lcdui_GameBlockImageData_finalize) {
    KNI_StartHandles(1);
    KNI_DeclareHandle(self);
    KNI_GetThisPointer(self);
    ipod_image_block_free((void *)GXAPI_GET_IMAGEDATA_PTR(self)->nativePixelData);
    KNI_EndHandles();
    KNI_ReturnVoid();
}
