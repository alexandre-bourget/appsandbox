#include "host_microphone.h"

#include <stdio.h>

static bool called;
static void unexpected_samples(void *, const int16_t *, UINT32)
{
    called = true;
}

int main()
{
    HANDLE stop = CreateEventW(nullptr, TRUE, TRUE, nullptr);
    if (!stop) { fprintf(stderr, "CreateEventW: %lu\n", GetLastError()); return 1; }

    // A caller that cancelled before starting must never open the microphone.
    if (asb_capture_default_host_microphone(stop, unexpected_samples, nullptr) != S_OK ||
        called) return 2;

    if (asb_capture_default_host_microphone(nullptr, unexpected_samples, nullptr) != E_INVALIDARG ||
        asb_capture_default_host_microphone(stop, nullptr, nullptr) != E_INVALIDARG)
        return 3;

    CloseHandle(stop);
    puts("host_microphone_test: PASS (no endpoint opened)");
    return 0;
}
