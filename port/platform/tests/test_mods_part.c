/* port/platform/mods_part.h: written after other bytes and read back; none, cut short, damaged */
#include "../mods_part.h"

#include <stdlib.h>
#include <string.h>

static int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                                \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

static const char *path;

static void put(const char *bytes, size_t size) {
    FILE *file = fopen(path, "wb");

    CHECK(file != NULL && fwrite(bytes, 1, size, file) == size);
    CHECK(file != NULL && fclose(file) == 0);
}

static void save(const char *text) {
    FILE *file = fopen(path, "wb");

    CHECK(file != NULL && fputs("the game's own part", file) >= 0 && mods_part_write(file, text));
    CHECK(file != NULL && fclose(file) == 0);
}

int main(int argc, char **argv) {
    static const char text[] = "{\"my-mod\":{\"gems\":3}}";
    char whole[256];
    size_t size, i;
    FILE *file;
    char *back;

    path = argc > 1 ? argv[1] : "mods_part_test.tmp";
    CHECK(mods_part_read("there/is/no/such/file") == NULL);
    put("", 0);
    CHECK(mods_part_read(path) == NULL);
    save(NULL);
    CHECK(mods_part_read(path) == NULL);
    save(text);
    back = mods_part_read(path);
    CHECK(back != NULL && strcmp(back, text) == 0);
    free(back);
    file = fopen(path, "rb");
    size = file != NULL ? fread(whole, 1, sizeof whole, file) : 0;
    CHECK(file != NULL && fclose(file) == 0);
    CHECK(size == 19 + sizeof text - 1 + 16);
    for (i = 19; i < size; i++) { /* cut short, and any byte of it wrong */
        put(whole, i);
        CHECK(mods_part_read(path) == NULL);
        whole[i] ^= 0x55;
        put(whole, size);
        CHECK(mods_part_read(path) == NULL);
        whole[i] ^= 0x55;
    }
    remove(path);
    printf(failures == 0 ? "ok\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
