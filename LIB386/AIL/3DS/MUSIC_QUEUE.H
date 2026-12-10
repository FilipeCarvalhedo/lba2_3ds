#pragma once

#include <stddef.h>
#include <string.h>

struct MusicQueue {
    unsigned char *data;
    size_t capacity;
    size_t start;
    size_t size;
};

static inline bool MusicQueue_Write(MusicQueue *queue, const void *data, size_t bytes) {
    if (bytes > queue->capacity - queue->size)
        return false;
    size_t end = (queue->start + queue->size) % queue->capacity;
    size_t first = queue->capacity - end;
    if (first > bytes)
        first = bytes;
    memcpy(queue->data + end, data, first);
    memcpy(queue->data, (const unsigned char *)data + first, bytes - first);
    queue->size += bytes;
    return true;
}

static inline size_t MusicQueue_Read(MusicQueue *queue, void *data, size_t bytes) {
    if (bytes > queue->size)
        bytes = queue->size;
    size_t first = queue->capacity - queue->start;
    if (first > bytes)
        first = bytes;
    memcpy(data, queue->data + queue->start, first);
    memcpy((unsigned char *)data + first, queue->data, bytes - first);
    queue->start = (queue->start + bytes) % queue->capacity;
    queue->size -= bytes;
    return bytes;
}