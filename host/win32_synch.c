/* (windows) WaitOnAddress and its wakers, as the game's Rust std names them at link. llvm-mingw carries no import
   library for api-ms-win-core-synch-l1-2-0.dll (its own Rust links them raw), so the game's link has no such library
   to take them from. They are defined here, forwarded to kernelbase's at run time (they are there on Windows 8 and
   later); on an older system with none the wait returns at once, as host/hos_thread.c's own waits do. Empty elsewhere
   (the Linux game has host/posix's futex ones). */

#ifdef _WIN32
#define DECLSPEC_IMPORT
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static BOOL(WINAPI *synch_wait)(volatile VOID *, PVOID, SIZE_T, DWORD);
static VOID(WINAPI *synch_wake_one)(PVOID);
static VOID(WINAPI *synch_wake_all)(PVOID);

static void synch_resolve(void) {
    static volatile LONG state;   /* (0 not looked up, 1 looking up, 2 done) */
    for (;;) {
        LONG s = InterlockedCompareExchange(&state, 0, 0);
        if (s == 2) return;
        if (InterlockedCompareExchange(&state, 1, 0) == 0) {
            HMODULE k = GetModuleHandleA("kernelbase.dll");
            if (k) {
                synch_wait = (void *)GetProcAddress(k, "WaitOnAddress");
                synch_wake_one = (void *)GetProcAddress(k, "WakeByAddressSingle");
                synch_wake_all = (void *)GetProcAddress(k, "WakeByAddressAll");
            }
            InterlockedExchange(&state, 2);
            return;
        }
        SwitchToThread();
    }
}

BOOL WINAPI WaitOnAddress(volatile VOID *address, PVOID compare, SIZE_T size, DWORD milliseconds) {
    synch_resolve();
    return synch_wait ? synch_wait(address, compare, size, milliseconds) : FALSE;
}
VOID WINAPI WakeByAddressSingle(PVOID address) {
    synch_resolve();
    if (synch_wake_one) synch_wake_one(address);
}
VOID WINAPI WakeByAddressAll(PVOID address) {
    synch_resolve();
    if (synch_wake_all) synch_wake_all(address);
}
#endif
