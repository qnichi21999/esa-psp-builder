#include <pspkernel.h>
PSP_MODULE_INFO("Chowdren PSP",0,0,1);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_MAIN_THREAD_STACK_SIZE_KB(512);
#ifdef ESA_PCM_BANK
// Let newlib size the heap from this model's available user partition.
// Leave space for the PSP audio, exit callback and system allocations.
PSP_HEAP_SIZE_KB(-1);
PSP_HEAP_THRESHOLD_SIZE_KB(1536);
#else
PSP_HEAP_SIZE_KB(14336);
#endif
