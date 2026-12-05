#include "eapp.h"
#include "timing.h"

/* These entry points are called across CLDC object files in the product VM. */
extern void *__real__ZN11JVMCompiler7compileEP9JVMMethodi(void *, int);
extern void __real__ZN13JVMObjectHeap7collectEj(unsigned);
extern void __real__ZN13JVMObjectHeap12full_collectEv(void);
extern int __real_eapp_file_read(struct eapp_file *, void *, size_t);
extern int __real_eapp_file_seek(struct eapp_file *, uint32_t);
extern int __real_eapp_data_write(const char *, const void *, size_t);

void *__wrap__ZN11JVMCompiler7compileEP9JVMMethodi(void *method, int bci)
{
    uint32_t start = phone_time_us();
    void *result = __real__ZN11JVMCompiler7compileEP9JVMMethodi(method, bci);
    phone_phase_us[PHONE_COMPILE] += phone_time_us() - start;
    return result;
}

void __wrap__ZN13JVMObjectHeap7collectEj(unsigned bytes)
{
    uint32_t start = phone_time_us();
    __real__ZN13JVMObjectHeap7collectEj(bytes);
    phone_phase_us[PHONE_GC] += phone_time_us() - start;
}

void __wrap__ZN13JVMObjectHeap12full_collectEv(void)
{
    uint32_t start = phone_time_us();
    __real__ZN13JVMObjectHeap12full_collectEv();
    phone_phase_us[PHONE_GC] += phone_time_us() - start;
}

int __wrap_eapp_file_read(struct eapp_file *file, void *data, size_t size)
{
    uint32_t start = phone_time_us();
    int result = __real_eapp_file_read(file, data, size);
    phone_phase_us[PHONE_FILE] += phone_time_us() - start;
    return result;
}

int __wrap_eapp_file_seek(struct eapp_file *file, uint32_t offset)
{
    uint32_t start = phone_time_us();
    int result = __real_eapp_file_seek(file, offset);
    phone_phase_us[PHONE_FILE] += phone_time_us() - start;
    return result;
}

int __wrap_eapp_data_write(const char *name, const void *data, size_t size)
{
    uint32_t start = phone_time_us();
    int result = __real_eapp_data_write(name, data, size);
    phone_phase_us[PHONE_FILE] += phone_time_us() - start;
    return result;
}

#ifdef PHONE_MEDIA
extern int __real_fka_player_start(int id);
int __wrap_fka_player_start(int id)
{
    int result = __real_fka_player_start(id);
    if (!result) phone_audio_player = (uint16_t)id;
    return result;
}
#endif
