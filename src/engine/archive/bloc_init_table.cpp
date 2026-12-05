extern "C" unsigned char **BLOC_InitTable(unsigned char **destination, void *blocks, int count) {
    auto *value = static_cast<unsigned char *>(blocks);
    if (count > 0) {
        do {
            *destination++ = value;
            value += 0x2000;
        } while (--count != 0);
    }
    return destination;
}
