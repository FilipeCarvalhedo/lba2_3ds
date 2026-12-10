#include "../SDL/AUDIO_DEVICE.H"
#include "../SDL/WAV_DECODE.H"
#include "MUSIC_QUEUE.H"

#include <3ds.h>
#include <AIL/STREAM.H>
#include <PLATFORM/PLATFORM.H>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { BUFFER_FRAMES = 1024, BUFFER_COUNT = 3, BUFFER_BYTES = BUFFER_FRAMES * 4,
       MUSIC_QUEUE_BYTES = 131072 };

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
    MusicQueue queue;
    int channel;
    int sourceFrameBytes;
    int sourceChannels;
    int sourceFormat;
    int queuedBufferBytes[BUFFER_COUNT];
};

static AILAudioStream *device;
static AILAudioStream *musicDevice;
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
bool AILAudio_Initialized(void) { return device != NULL; }
bool AILAudio_LoadWAVMemory(const void *data, int bytes, AILAudioSpec *spec, U8 **pcm, U32 *pcmBytes) {
    return AILWav_DecodeMemory(data, bytes, spec, pcm, pcmBytes);
}

static void MusicThread(void *argument) {
    AILAudioStream *stream = (AILAudioStream *)argument;
    U8 source[BUFFER_BYTES];
    while (__atomic_load_n(&stream->running, __ATOMIC_ACQUIRE)) {
        LightLock_Lock(&stream->lock);
        for (int index = 0; index < BUFFER_COUNT; ++index) {
            ndspWaveBuf *buffer = &stream->buffers[index];
            if (buffer->status != NDSP_WBUF_FREE && buffer->status != NDSP_WBUF_DONE)
                continue;
            stream->queuedBufferBytes[index] = 0;
            if (stream->paused || stream->queue.size < (size_t)stream->sourceFrameBytes)
                continue;
            size_t frames = stream->queue.size / (size_t)stream->sourceFrameBytes;
            if (frames > BUFFER_FRAMES)
                frames = BUFFER_FRAMES;
            size_t bytes = frames * (size_t)stream->sourceFrameBytes;
            S16 *samples = stream->samples + index * BUFFER_FRAMES * 2;
            MusicQueue_Read(&stream->queue, source, bytes);
            if (stream->sourceFormat == AIL_AUDIO_U8) {
                for (size_t sample = 0; sample < bytes; ++sample)
                    samples[sample] = (S16)(((int)source[sample] - 128) * 256);
            } else {
                memcpy(samples, source, bytes);
            }
            buffer->nsamples = (u32)frames;
            stream->queuedBufferBytes[index] = (int)bytes;
            DSP_FlushDataCache(samples, frames * (size_t)stream->sourceChannels * sizeof(S16));
            ndspChnWaveBufAdd(stream->channel, buffer);
        }
        LightLock_Unlock(&stream->lock);
        svcSleepThread(5000000);
    }
}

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
    if (!stream || (stream != device && stream != musicDevice))
        return;
    __atomic_store_n(&stream->running, 0, __ATOMIC_RELEASE);
    threadJoin(stream->thread, U64_MAX);
    threadFree(stream->thread);
    ndspChnWaveBufClear(stream->channel);
    if (stream == device)
        ndspExit();
    free(stream->queue.data);
    linearFree(stream->samples);
    if (stream == musicDevice)
        musicDevice = NULL;
    else
        device = NULL;
    free(stream);
}

static void ShutdownAudio(void) {
    StopStream();
    AILAudio_Destroy(musicDevice);
    AILAudio_Destroy(device);
}

static AILAudioStream *OpenMusic(const AILAudioSpec *spec) {
    if (!device || musicDevice || !spec || spec->freq <= 0 ||
        (spec->channels != 1 && spec->channels != 2) ||
        (spec->format != AIL_AUDIO_S16 && spec->format != AIL_AUDIO_U8)) {
        AIL_SetError("Unsupported music stream");
        return NULL;
    }
    AILAudioStream *stream = (AILAudioStream *)calloc(1, sizeof(*stream));
    if (!stream)
        return NULL;
    stream->samples = (S16 *)linearAlloc(BUFFER_BYTES * BUFFER_COUNT);
    stream->queue.data = (unsigned char *)malloc(MUSIC_QUEUE_BYTES);
    if (!stream->samples || !stream->queue.data) {
        if (stream->samples)
            linearFree(stream->samples);
        free(stream->queue.data);
        free(stream);
        AIL_SetError("Music buffer allocation failed");
        return NULL;
    }
    stream->queue.capacity = MUSIC_QUEUE_BYTES;
    stream->channel = 1;
    stream->sourceChannels = spec->channels;
    stream->sourceFormat = spec->format;
    stream->sourceFrameBytes = spec->channels * (spec->format == AIL_AUDIO_U8 ? 1 : 2);
    stream->paused = true;
    LightLock_Init(&stream->lock);
    ndspChnReset(stream->channel);
    ndspChnSetInterp(stream->channel, NDSP_INTERP_LINEAR);
    ndspChnSetRate(stream->channel, (float)spec->freq);
    ndspChnSetFormat(stream->channel, spec->channels == 1 ? NDSP_FORMAT_MONO_PCM16 : NDSP_FORMAT_STEREO_PCM16);
    float mix[12] = { 1.0f, 1.0f };
    ndspChnSetMix(stream->channel, mix);
    for (int index = 0; index < BUFFER_COUNT; ++index)
        stream->buffers[index].data_vaddr = stream->samples + index * BUFFER_FRAMES * 2;
    __atomic_store_n(&stream->running, 1, __ATOMIC_RELEASE);
    stream->thread = threadCreate(MusicThread, stream, 0x8000, 0x30, -2, false);
    if (!stream->thread) {
        linearFree(stream->samples);
        free(stream->queue.data);
        free(stream);
        AIL_SetError("Music thread creation failed");
        return NULL;
    }
    musicDevice = stream;
    return stream;
}

AILAudioStream *AILAudio_Open(const AILAudioSpec *spec, AILAudioCallback callback, void *userdata) {
    if (!callback)
        return OpenMusic(spec);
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
    if (stream == musicDevice) {
        if (!data || bytes < 0 || bytes % stream->sourceFrameBytes)
            return false;
        LightLock_Lock(&stream->lock);
        bool result = MusicQueue_Write(&stream->queue, data, (size_t)bytes);
        LightLock_Unlock(&stream->lock);
        return result;
    }
    if (!stream->writing || bytes < 0 || bytes > BUFFER_BYTES - stream->written)
        return false;
    memcpy((U8 *)stream->writing + stream->written, data, (size_t)bytes);
    stream->written += bytes;
    return true;
}

bool AILAudio_Resume(AILAudioStream *stream) {
    LightLock_Lock(&stream->lock);
    stream->paused = false;
    if (stream == musicDevice)
        ndspChnSetPaused(stream->channel, false);
    LightLock_Unlock(&stream->lock);
    return true;
}

bool AILAudio_Pause(AILAudioStream *stream) {
    LightLock_Lock(&stream->lock);
    stream->paused = true;
    if (stream == musicDevice)
        ndspChnSetPaused(stream->channel, true);
    LightLock_Unlock(&stream->lock);
    return true;
}

bool AILAudio_Flush(AILAudioStream *stream) { return stream == musicDevice; }

int AILAudio_Queued(AILAudioStream *stream) {
    if (stream != musicDevice)
        return -1;
    LightLock_Lock(&stream->lock);
    int bytes = (int)stream->queue.size;
    for (int index = 0; index < BUFFER_COUNT; ++index) {
        if (stream->buffers[index].status != NDSP_WBUF_FREE &&
            stream->buffers[index].status != NDSP_WBUF_DONE)
            bytes += stream->queuedBufferBytes[index];
    }
    LightLock_Unlock(&stream->lock);
    return bytes;
}

bool AILAudio_Gain(AILAudioStream *stream, float gain) {
    if (stream != musicDevice)
        return false;
    if (gain < 0.0f)
        gain = 0.0f;
    if (gain > 1.0f)
        gain = 1.0f;
    float mix[12] = { gain, gain };
    LightLock_Lock(&stream->lock);
    ndspChnSetMix(stream->channel, mix);
    LightLock_Unlock(&stream->lock);
    return true;
}