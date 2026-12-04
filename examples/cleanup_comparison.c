#include <string.h>

extern void use_buffer(void *);

void cleanup_comparison(unsigned char key) {
    unsigned char buffer[8];
    buffer[0] = key;
    use_buffer(buffer);
    memset(buffer, 0, sizeof buffer);
}

void public_overwrite(unsigned char key) {
    unsigned char buffer[8];
    buffer[0] = key;
    use_buffer(buffer);
    memset(buffer, 0xaa, sizeof buffer);
}
