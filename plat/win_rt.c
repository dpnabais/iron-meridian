/* Glue between objects built for the MSVC ABI and the mingw-w64 C runtime. */
__asm__(".globl __chkstk\n__chkstk:\n jmp ___chkstk_ms\n");
int _fltused = 0x9875;
void __blood_default_blood_restore_abnormal_exit(void);
void __blood_default_blood_restore_abnormal_exit_async(void);
/* The runtime asks for these through /alternatename, which GNU ld does not read. */
void blood_restore_abnormal_exit(void) { __blood_default_blood_restore_abnormal_exit(); }
void blood_restore_abnormal_exit_async(void) { __blood_default_blood_restore_abnormal_exit_async(); }
