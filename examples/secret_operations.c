#include <stddef.h>

typedef int (*Callback)(int);

int dispatch(int key, Callback first, Callback second) {
    Callback callback = key ? first : second;
    return callback(0);
}

void copy_bytes(unsigned key, char *dest, const char *src) {
    __builtin_memcpy(dest, src, key & 7u);
}

static void put(int *out, int key) {
    *out = key;
}

int check_output(int key) {
    int value;
    put(&value, key);
    if (value)
        return 1;
    return 0;
}
