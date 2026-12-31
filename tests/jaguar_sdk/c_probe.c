_Static_assert(sizeof(unsigned long) == 4, "Expected 32-bit Jaguar words");

unsigned long libregecko_c_probe(unsigned long value) {
    return value / 7UL;
}
