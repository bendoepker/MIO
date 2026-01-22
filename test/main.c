#include "../mediaio.h"
#define COBJMACROS
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <stdint.h>
#include <stdlib.h>

#pragma comment(lib, "ole32.lib")

const CLSID CLSID_MMDeviceEnumerator = {0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}};
const IID IID_IMMDeviceEnumerator = {0xA95664D2, 0x9614, 0x4F35, {0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6}};
const IID IID_IAudioCaptureClient = {0xC8ADBD64, 0xE71E, 0x48A0, {0xA4, 0xDE, 0x18, 0x5C, 0x39, 0x5C, 0xD3, 0x17}};
const IID IID_IAudioRenderClient = {0xF294ACFC, 0x3146, 0x4483, {0xA7, 0xBF, 0xAD, 0xDC, 0xA7, 0xC2, 0x60, 0xE2}};
const IID IID_IAudioClient = {0x1CB9AD4C, 0xDBFA, 0x4C32, {0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2}};

int main()
{
    HRESULT hr;
    IMMDeviceEnumerator *enumerator = NULL;
    IMMDevice *device = NULL;
    IAudioClient *audioClient = NULL;
    IAudioRenderClient *renderClient = NULL;

    CoInitialize(NULL);

    // Get default audio device
    hr = CoCreateInstance(
        &CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL,
        &IID_IMMDeviceEnumerator, (void**)&enumerator);

    if (FAILED(hr)) goto cleanup;

    hr = IMMDeviceEnumerator_GetDefaultAudioEndpoint(
        enumerator, eRender, eConsole, &device);

    if (FAILED(hr)) goto cleanup;

    hr = IMMDevice_Activate(
        device, &IID_IAudioClient, CLSCTX_ALL, NULL,
        (void**)&audioClient);

    if (FAILED(hr)) goto cleanup;

    MIOStream *s = MIO_OpenStream("../test.wav", READ);
    if(!s)
        goto cleanup;

    // Define PCM format
    WAVEFORMATEX wf = {0};
    wf.wFormatTag      = s->wav.fmt.af;
    wf.nChannels       = s->wav.fmt.nch;
    wf.nSamplesPerSec  = s->wav.fmt.sr;
    wf.wBitsPerSample  = s->wav.fmt.bs;
    wf.nBlockAlign     = s->wav.fmt.bb;
    wf.nAvgBytesPerSec = s->wav.fmt.br;

    // Initialize audio client (shared mode)
    hr = IAudioClient_Initialize(
        audioClient,
        AUDCLNT_SHAREMODE_SHARED,
        0,
        10000000,  // 1 second buffer (100ns units)
        0,
        &wf,
        NULL);

    if (FAILED(hr)) {
        goto cleanup;
    }

    hr = IAudioClient_GetService( audioClient, &IID_IAudioRenderClient, (void**)&renderClient);
    if (FAILED(hr)) goto cleanup;

    uint32_t buffer_frames;
    hr = IAudioClient_GetBufferSize(audioClient, &buffer_frames);
    if (FAILED(hr)) goto cleanup;

    hr = IAudioClient_Start(audioClient);
    if (FAILED(hr)) goto cleanup;

    uint32_t buffer_size = buffer_frames * s->wav.fmt.bb;
    float *buf = (float*)malloc(buffer_size);

    for(;;) {
        uint32_t padding_frames;
        IAudioClient_GetCurrentPadding(audioClient, &padding_frames);
        uint32_t available_frames = buffer_frames - padding_frames;
        if(available_frames == 0) {
            Sleep(1);
            continue;
        }

        uint32_t max_bytes = available_frames * s->wav.fmt.nch;

        uint32_t num_read = MIO_ReadData(s, buf, max_bytes);
        if(!num_read)
            break;

        BYTE *buffer = NULL;
        uint32_t num_to_write = num_read / s->wav.fmt.nch;
        hr = IAudioRenderClient_GetBuffer(renderClient, num_to_write, &buffer);
        memcpy(buffer, buf, num_to_write * s->wav.fmt.bb);
        IAudioRenderClient_ReleaseBuffer(renderClient, num_to_write, 0);
    }

    Sleep(200);

cleanup:
    if (renderClient) IAudioRenderClient_Release(renderClient);
    if (audioClient)  IAudioClient_Release(audioClient);
    if (device)       IMMDevice_Release(device);
    if (enumerator)   IMMDeviceEnumerator_Release(enumerator);

    CoUninitialize();
}
