#ifndef ASB_HOST_MICROPHONE_H
#define ASB_HOST_MICROPHONE_H

#include <windows.h>
#include <stdint.h>

enum { ASB_MIC_RATE = 48000 };

// Mono PCM16 at ASB_MIC_RATE. Null samples denote silence for the supplied
// frame count. A consumer must not block, keep the borrowed buffer, or write
// it to disk.
typedef void (*AsbMicSink)(void *context, const int16_t *samples, UINT32 frames);

// Intended for a dedicated host thread, and only after explicit user opt-in
// and guest capture readiness. Returns on cancellation or device error.
HRESULT asb_capture_default_host_microphone(HANDLE stop, AsbMicSink sink, void *context);

#endif
