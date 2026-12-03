#include <stddef.h>
#include <stdlib.h>
#include <unistd.h>

extern void use_buffer(void *);
extern void explicit_bzero(void *, size_t);

void clean_on_success(unsigned char key, int failed) {
    unsigned char buffer[8];
    buffer[0] = key;
    use_buffer(buffer);
    if (failed)
        return;
    explicit_bzero(buffer, sizeof buffer);
}

void output_byte(unsigned char key) {
    unsigned char byte = key;
    write(1, &byte, sizeof byte);
}

void *allocate_slots(unsigned key) {
    return malloc(1u + (key & 15u));
}

void output_count(unsigned key) {
    const char message[] = "example";
    write(1, message, key & 7u);
}

void clean_on_every_exit(unsigned char key) {
    unsigned char buffer[8];
    buffer[0] = key;
    use_buffer(buffer);
    explicit_bzero(buffer, sizeof buffer);
}
