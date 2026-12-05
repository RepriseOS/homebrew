#include "eapp.h"
#include <stdio.h>
#include <string.h>

extern void __real__ZN12JVMThrowable17print_stack_traceEv(void *throwable);
extern void __real_JVMSPI_PrintRaw(const char *text);
extern char phone_heap_note[];
extern unsigned frames;

/* The MIDlet loader prints its Throwable before blocking in the Exception alert. */
static char report[8192];
static size_t used;
static int capturing;
static unsigned sequence;

void __wrap_JVMSPI_PrintRaw(const char *text)
{
    if (capturing) {
        size_t bytes = strlen(text);
        if (bytes > sizeof report - used) bytes = sizeof report - used;
        memcpy(report + used, text, bytes);
        used += bytes;
    }
    __real_JVMSPI_PrintRaw(text);
}

void __wrap__ZN12JVMThrowable17print_stack_traceEv(void *throwable)
{
    used = (size_t)snprintf(report, sizeof report, "%sException %u at frame %u\n",
                            phone_heap_note, ++sequence, frames);
    capturing = 1;
    __real__ZN12JVMThrowable17print_stack_traceEv(throwable);
    capturing = 0;
    eapp_data_write("exception.log", report, used);
}
