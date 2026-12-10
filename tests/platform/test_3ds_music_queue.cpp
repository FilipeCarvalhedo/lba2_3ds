#include "../test_harness.h"
#include "MUSIC_QUEUE.H"

static void test_queue_wrap_and_capacity(void) {
    unsigned char storage[8];
    unsigned char output[8] = {};
    const unsigned char first[] = {1, 2, 3, 4, 5, 6};
    const unsigned char second[] = {7, 8, 9, 10, 11};
    const unsigned char expected[] = {4, 5, 6, 7, 8, 9, 10, 11};
    MusicQueue queue = {storage, sizeof(storage), 0, 0};

    ASSERT_TRUE(MusicQueue_Write(&queue, first, sizeof(first)));
    ASSERT_EQ_UINT(3, MusicQueue_Read(&queue, output, 3));
    ASSERT_TRUE(MusicQueue_Write(&queue, second, sizeof(second)));
    ASSERT_TRUE(!MusicQueue_Write(&queue, first, 1));
    ASSERT_EQ_UINT(8, MusicQueue_Read(&queue, output, sizeof(output)));
    ASSERT_TRUE(memcmp(output, expected, sizeof(expected)) == 0);
    ASSERT_EQ_UINT(0, queue.size);
    ASSERT_EQ_UINT(0, MusicQueue_Read(&queue, output, 1));
}

int main(void) {
    RUN_TEST(test_queue_wrap_and_capacity);
    TEST_SUMMARY();
    return test_failures != 0;
}