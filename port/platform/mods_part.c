/* The mods' part of a save file (port/platform/mods_part.h). Host code. */
#include "mods_part.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define MAGIC "STMODS1"
#define MOST_BYTES (16u << 20)

typedef struct {
    uint32_t size;
    uint32_t hash;
    char magic[8];
} End;

_Static_assert(sizeof(End) == 16, "the end of a save's mods' part is 16 bytes");

/* FNV-1a */
static uint32_t hash_of(const char *text, size_t size) {
    uint32_t hash = 2166136261u;
    size_t i;

    for (i = 0; i < size; i++) {
        hash = (hash ^ (unsigned char)text[i]) * 16777619u;
    }
    return hash;
}

int mods_part_write(FILE *file, const char *text) {
    size_t size = text != NULL ? strlen(text) : 0;
    End end = {0};

    if (size == 0) {
        return 1;
    }
    if (size > MOST_BYTES) {
        return 0;
    }
    end.size = (uint32_t)size;
    end.hash = hash_of(text, size);
    memcpy(end.magic, MAGIC, sizeof end.magic);
    return fwrite(text, 1, size, file) == size && fwrite(&end, sizeof end, 1, file) == 1;
}

char *mods_part_read(const char *path) {
    FILE *file = fopen(path, "rb");
    char *text = NULL;
    End end;

    if (file == NULL) {
        return NULL;
    }
    if (fseek(file, -(long)sizeof end, SEEK_END) == 0 && fread(&end, sizeof end, 1, file) == 1 &&
        memcmp(end.magic, MAGIC, sizeof end.magic) == 0 && end.size <= MOST_BYTES &&
        fseek(file, -(long)(sizeof end + end.size), SEEK_END) == 0) {
        text = malloc((size_t)end.size + 1);
    }
    if (text != NULL) {
        if (fread(text, 1, end.size, file) == end.size && hash_of(text, end.size) == end.hash) {
            text[end.size] = 0;
        } else {
            free(text);
            text = NULL;
        }
    }
    fclose(file);
    return text;
}
