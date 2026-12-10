#include "../SDL/SDK.H"

#include <3ds.h>
#include <stdlib.h>

struct AILThread {
    Thread handle;
    AILThreadFunction function;
    void *data;
};

struct AILSemaphore {
    LightEvent event;
};

static void ThreadMain(void *argument) {
    AILThread *thread = (AILThread *)argument;
    thread->function(thread->data);
}

AILThread *AIL_CreateThread(AILThreadFunction function, const char *name, void *data) {
    (void)name;
    AILThread *thread = (AILThread *)calloc(1, sizeof(*thread));
    if (!thread)
        return NULL;
    thread->function = function;
    thread->data = data;
    thread->handle = threadCreate(ThreadMain, thread, 0x10000, 0x30, -2, false);
    if (!thread->handle) {
        free(thread);
        return NULL;
    }
    return thread;
}

void AIL_WaitThread(AILThread *thread) {
    if (!thread)
        return;
    threadJoin(thread->handle, U64_MAX);
    threadFree(thread->handle);
    free(thread);
}

AILSemaphore *AIL_CreateSemaphore(U32 initial) {
    AILSemaphore *semaphore = (AILSemaphore *)malloc(sizeof(*semaphore));
    if (!semaphore)
        return NULL;
    LightEvent_Init(&semaphore->event, RESET_ONESHOT);
    if (initial)
        LightEvent_Signal(&semaphore->event);
    return semaphore;
}

void AIL_DestroySemaphore(AILSemaphore *semaphore) { free(semaphore); }

int AIL_WaitSemaphoreTimeout(AILSemaphore *semaphore, int timeoutMs) {
    return LightEvent_WaitTimeout(&semaphore->event,
                                  timeoutMs < 0 ? -1 : (s64)timeoutMs * 1000000) ? 1 : 0;
}

bool AIL_SignalSemaphore(AILSemaphore *semaphore) {
    LightEvent_Signal(&semaphore->event);
    return true;
}