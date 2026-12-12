extern int ipod_load_cached_png(const unsigned short *name, int length, unsigned char **raw);
extern void ipod_free(void *);

{
    jboolean status = KNI_FALSE;
    jchar name[128];
    int length;
    unsigned char *raw = NULL;
    KNI_StartHandles(3);
    KNI_DeclareHandle(path);
    KNI_DeclareHandle(image);
    KNI_DeclareHandle(empty);
    KNI_GetParameterAsObject(3, path);
    KNI_GetParameterAsObject(1, image);
    if (!KNI_IsNullHandle(path)) {
        length = KNI_GetStringLength(path);
        if (length > 0 && length <= 128) {
            KNI_GetStringRegion(path, 0, length, name);
            length = ipod_load_cached_png(name, length, &raw);
            if (length > 0) {
                status = gx_load_imagedata_from_raw_buffer(KNIPASSARGS
                    image, raw, empty, 0, length);
                ipod_free(raw);
            }
        }
    }
    KNI_EndHandles();
    KNI_ReturnBoolean(status);
}
