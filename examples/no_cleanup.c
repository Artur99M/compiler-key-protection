extern void use_buffer(void *);

void no_cleanup(unsigned char key) {
    unsigned char buffer[8];
    buffer[0] = key;
    use_buffer(buffer);
}
