/* A prebuilt ARM object can call this local veneer with BL from any module base. */
#define VENEER(name) __asm__(".arm\n.text\n.align 2\n.global __wrap_" #name "\n.type __wrap_" #name ",%function\n__wrap_" #name ":\nldr pc,[pc,#-4]\n.word __real_" #name "\n")
VENEER(memcpy);
VENEER(memset);
VENEER(memcmp);
VENEER(memmove);
VENEER(__aeabi_uidiv);
VENEER(__aeabi_uidivmod);
VENEER(__aeabi_idiv0);
VENEER(__aeabi_ldiv0);
VENEER(__aeabi_idiv);
VENEER(__aeabi_idivmod);

#ifdef PHONE_MEDIA
VENEER(ipod_audio_start);
VENEER(ipod_audio_stop);
#endif
