#include "eapp.h"
struct phone_host {
    void (*present)(const unsigned short *, int, int, int, int, int, int);
    void (*idle)(long long);
    int (*key)(int *,int *);
};
struct phone_game { void (*start)(const struct phone_host *); void (*stop)(void); };

enum { PHONE_SAMPLE_STORAGE_BYTES = 704 * 1024 };
extern unsigned char phone_sample_storage[PHONE_SAMPLE_STORAGE_BYTES];
extern char phone_heap_note[40];
