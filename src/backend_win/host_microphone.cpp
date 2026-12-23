#include "host_microphone.h"

#include <audioclient.h>
#include <mmdeviceapi.h>

static HRESULT stopped(HANDLE stop)
{
    DWORD result = WaitForSingleObject(stop, 0);
    if (result == WAIT_OBJECT_0) return S_OK;
    if (result == WAIT_TIMEOUT) return S_FALSE;
    return result == WAIT_FAILED ? HRESULT_FROM_WIN32(GetLastError()) : E_INVALIDARG;
}

static HRESULT drain(IAudioCaptureClient *capture, HANDLE stop, AsbMicSink sink, void *context)
{
    for (;;) {
        HRESULT hr = stopped(stop);
        if (hr != S_FALSE) return hr;

        BYTE *buffer = nullptr;
        UINT32 frames = 0;
        DWORD flags = 0;
        hr = capture->GetBuffer(&buffer, &frames, &flags, nullptr, nullptr);
        if (hr == AUDCLNT_S_BUFFER_EMPTY) return S_FALSE;
        if (FAILED(hr)) return hr;

        // Do not hand further audio to the sink if cancellation arrived
        // during GetBuffer. Always release an acquired buffer.
        HRESULT stop_result = stopped(stop);
        if (frames && stop_result == S_FALSE)
            sink(context, (flags & AUDCLNT_BUFFERFLAGS_SILENT) ? nullptr :
                 reinterpret_cast<const int16_t *>(buffer), frames);
        hr = capture->ReleaseBuffer(frames);
        if (FAILED(hr)) return hr;
        if (stop_result != S_FALSE) return stop_result;
    }
}

HRESULT asb_capture_default_host_microphone(HANDLE stop, AsbMicSink sink, void *context)
{
    if (!stop || !sink) return E_INVALIDARG;
    HRESULT hr = stopped(stop);
    if (hr != S_FALSE) return hr;

    hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hr)) return hr;

    IMMDeviceEnumerator *enumerator = nullptr;
    IMMDevice *device = nullptr;
    IAudioClient *audio = nullptr;
    IAudioCaptureClient *capture = nullptr;
    HANDLE ready = nullptr;
    bool started = false;
    WAVEFORMATEX format = { WAVE_FORMAT_PCM, 1, ASB_MIC_RATE, ASB_MIC_RATE * 2, 2, 16, 0 };

    hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
                          IID_PPV_ARGS(&enumerator));
    if (SUCCEEDED(hr)) hr = enumerator->GetDefaultAudioEndpoint(eCapture, eMultimedia, &device);
    if (SUCCEEDED(hr)) hr = device->Activate(__uuidof(IAudioClient), CLSCTX_INPROC_SERVER,
                                             nullptr, reinterpret_cast<void **>(&audio));
    if (SUCCEEDED(hr))
        hr = audio->Initialize(AUDCLNT_SHAREMODE_SHARED,
                               AUDCLNT_STREAMFLAGS_EVENTCALLBACK |
                               AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM |
                               AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
                               0, 0, &format, nullptr);
    if (SUCCEEDED(hr)) {
        ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!ready) hr = HRESULT_FROM_WIN32(GetLastError());
    }
    if (SUCCEEDED(hr)) hr = audio->SetEventHandle(ready);
    if (SUCCEEDED(hr)) hr = audio->GetService(IID_PPV_ARGS(&capture));
    if (SUCCEEDED(hr)) {
        hr = stopped(stop);
        if (hr == S_FALSE) {
            hr = audio->Start();
            started = SUCCEEDED(hr);
        }
    }

    if (started) {
        const HANDLE events[] = {stop, ready};
        for (;;) {
            DWORD result = WaitForMultipleObjects(ARRAYSIZE(events), events, FALSE, INFINITE);
            if (result == WAIT_OBJECT_0) { hr = S_OK; break; }
            if (result != WAIT_OBJECT_0 + 1) {
                hr = result == WAIT_FAILED ? HRESULT_FROM_WIN32(GetLastError()) : E_UNEXPECTED;
                break;
            }
            hr = drain(capture, stop, sink, context);
            if (hr != S_FALSE) break;
        }
        audio->Stop();
    }

    if (capture) capture->Release();
    if (audio) audio->Release();
    if (ready) CloseHandle(ready);
    if (device) device->Release();
    if (enumerator) enumerator->Release();
    CoUninitialize();
    return hr;
}
