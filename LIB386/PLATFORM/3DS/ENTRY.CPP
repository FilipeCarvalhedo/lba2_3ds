#include <stdlib.h>

int Lba2Main(int argc, char *argv[]);

int main(int argc, char *argv[]) {
    if (!getenv("LBA2_GAME_DIR"))
        setenv("LBA2_GAME_DIR", "sdmc:/lba2/", 1);
    return Lba2Main(argc, argv);
}