#include <stdlib.h>

int Lba2Main(int argc, char *argv[]);
void ThreeDS_RegisterGamePanel(void);

int main(int argc, char *argv[]) {
    ThreeDS_RegisterGamePanel();
    if (!getenv("LBA2_GAME_DIR"))
        setenv("LBA2_GAME_DIR", "sdmc:/lba2/", 1);
    return Lba2Main(argc, argv);
}