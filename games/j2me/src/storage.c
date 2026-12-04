#include "saves.h"
#include "eapp.h"
#include "vm/vm.h"
#include "pal/pal.h"

static int load(Thread *thread, Slot *args, Slot *result)
{
    (void)args;
    uint8_t *bytes;
    size_t size = saves_load(&bytes);
    if (bytes) {
        Array *data = vm_new_prim_array(thread, 'B', size);
        if (data) {
            memcpy(ARRAY_DATA(data, uint8_t), bytes, size);
            result->ref = (Object *)data;
        }
        eapp_free(bytes);
    }
    return NATIVE_OK;
}

static int save(Thread *thread, Slot *args, Slot *result)
{
    (void)thread;
    Object *data = args[0].ref;
    saves_write(ARRAY_DATA(data, uint8_t), ARRAY_LEN(data));
    (void)result;
    return NATIVE_OK;
}

static int fail(Thread *thread, Slot *args, Slot *result)
{
    (void)thread;
    (void)args;
    (void)result;
    pal_fatal("Game save failed");
}

void midp_storage_init(void)
{
    static const NativeEntry methods[] = {
        {"nanojava/Storage", "loadFile", "()[B", load},
        {"nanojava/Storage", "saveFile", "([B)V", save},
        {"nanojava/Storage", "saveFailed", "()V", fail},
        {NULL, NULL, NULL, NULL}
    };
    native_register(methods);
}
