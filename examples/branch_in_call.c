int f(int i) {
    int q = i + 1;
    return q;
}

int g(int i) {
    int q = i + 1;
    int w = f(q);
    return w;
}

int call(int i) {
    int q = i + 1;
    int w = g(q);
    if (w % 2 == 0) {
        return 1;
    }
    return w;
}
