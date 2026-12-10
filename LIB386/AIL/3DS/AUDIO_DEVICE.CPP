#include "../SDL/AUDIO_DEVICE.H"

#include <3ds.h>
#include <PLATFORM/PLATFORM.H>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { BUFFER_FRAMES = 1024, BUFFER_COUNT = 3, BUFFER_BYTES = BUFFER_FRAMES * 4 };

struct AILAudioStream {
    AILAudioCallback callback;
    void *userdata;
    LightLock lock;
    Thread thread;
    ndspWaveBuf buffers[BUFFER_COUNT];
    S16 *samples;
    S16 *writing;
    int written;
    bool paused;
    volatile int running;
};

static AILAudioStream *device;
static char audioErrorText[128];

void AIL_Log(const char *format, ...) {
    char text[512];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    Platform_Log(PLATFORM_LOG_INFO, "%s", text);
}

bool AIL_SetError(const char *format, ...) {
    va_list args;
    va_start(args, format);
    vsnprintf(audioErrorText, sizeof(audioErrorText), format, args);
    va_end(args);
    return false;
}

const char *AIL_GetError(void) { return audioErrorText; }
U64 AIL_Ticks() { return g_platform.system.ticks_ms(); }

static void AudioThread(void *argument) {
    AILAudioStream *stream = (AILAudioStream *)argument;
    while (__atomic_load_n(&stream->running, __ATOMIC_ACQUIRE)) {
        for (int index = 0; index < BUFFER_COUNT; ++index) {
            ndspWaveBuf *buffer = &stream->buffers[index];
            if (buffer->status != NDSP_WBUF_FREE && buffer->status != NDSP_WBUF_DONE)
                continue;
            LightLock_Lock(&stream->lock);
            stream->writing = stream->samples + index * BUFFER_FRAMES * 2;
            stream->written = 0;
            memset(stream->writing, 0, BUFFER_BYTES);
            if (!stream->paused)
                stream->callback(stream->userdata, stream, BUFFER_BYTES, BUFFER_BYTES);
            DSP_FlushDataCache(stream->writing, BUFFER_BYTES);
            ndspChnWaveBufAdd(0, buffer);
            stream->writing = NULL;
            LightLock_Unlock(&stream->lock);
        }
        svcSleepThread(5000000);
    }
}

void AILAudio_Destroy(AILAudioStream *stream) {
    if (!stream || stream != device)
        return;
    __atomic_store_n(&stream->running, 0, __ATOMIC_RELEASE);
    threadJoin(stream->thread, U64_MAX);
    threadFree(stream->thread);
    ndspChnWaveBufClear(0);
    ndspExit();
    linearFree(stream->samples);
    free(stream);
    device = NULL;
}

static void ShutdownAudio(void) { AILAudio_Destroy(device); }

AILAudioStream *AILAudio_Open(const AILAudioSpec *spec, AILAudioCallback callback, void *userdata) {
    if (device || !spec || spec->freq != 44100 || spec->channels != 2 ||
        spec->format != AIL_AUDIO_S16 || !callback) {
        AIL_SetError("Unsupported audio stream");
        return NULL;
    }
    Result result = ndspInit();
    if (R_FAILED(result)) {
        AIL_SetError("ndspInit failed: 0x%08lx", (unsigned long)result);
        return NULL;
    }
    AILAudioStream *stream = (AILAudioStream *)calloc(1, sizeof(*stream));
    if (!stream) {
        ndspExit();
        AIL_SetError("Audio stream allocation failed");
        return NULL;
    }
    stream->samples = (S16 *)linearAlloc(BUFFER_BYTES * BUFFER_COUNT);
    if (!stream->samples) {
        free(stream);
        ndspExit();
        AIL_SetError("Audio buffer allocation failed");
        return NULL;
    }
    stream->callback = callback;
    stream->userdata = userdata;
    stream->paused = true;
    LightLock_Init(&stream->lock);
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnReset(0);
    ndspChnSetInterp(0, NDSP_INTERP_NONE);
    ndspChnSetRate(0, 44100.0f);
    ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16);
    float mix[12] = { 1.0f, 1.0f };
    ndspChnSetMix(0, mix);
    for (int index = 0; index < BUFFER_COUNT; ++index) {
        stream->buffers[index].data_vaddr = stream->samples + index * BUFFER_FRAMES * 2;
        stream->buffers[index].nsamples = BUFFER_FRAMES;
    }
    __atomic_store_n(&stream->running, 1, __ATOMIC_RELEASE);
    stream->thread = threadCreate(AudioThread, stream, 0x8000, 0x30, -2, false);
    if (!stream->thread) {
        linearFree(stream->samples);
        free(stream);
        ndspExit();
        AIL_SetError("Audio thread creation failed");
        return NULL;
    }
    device = stream;
    atexit(ShutdownAudio);
    return stream;
}

void AILAudio_Lock(AILAudioStream *stream) { LightLock_Lock(&stream->lock); }
void AILAudio_Unlock(AILAudioStream *stream) { LightLock_Unlock(&stream->lock); }

bool AILAudio_Put(AILAudioStream *stream, const void *data, int bytes) {
    if (!stream->writing || bytes < 0 || bytes > BUFFER_BYTES - stream->written)
        return false;
    memcpy((U8 *)stream->writing + stream->written, data, (size_t)bytes);
    stream->written += bytes;
    return true;
}

bool AILAudio_Resume(AILAudioStream *stream) {
    LightLock_Lock(&stream->lock);
    stream->paused = false;
    LightLock_Unlock(&stream->lock);
    return true;
}

bool AILAudio_Pause(AILAudioStream *stream) {
    LightLock_Lock(&stream->lock);
    stream->paused = true;
    LightLock_Unlock(&stream->lock);
    return true;
}