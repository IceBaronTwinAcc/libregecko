extern "C" unsigned short gGameIntegerMinusOneGlyph;
extern "C" char *format_integer_inner(unsigned int value, char *output, int base) {
    char digits[32];
    char *outputCursor = output;
    char *digitCursor = digits;
    if (value == 0) {
        *(unsigned short *)output = gGameIntegerMinusOneGlyph;
        return output;
    } else {
        if (base > 36 || base <= 1)
            base = 10;
        if (base == 10 && (int)value < 0) {
            outputCursor = output + 1;
            *output = '-';
            value = -value;
        }
        if (value != 0) {
            do {
                *digitCursor = (char)((unsigned int)value % (unsigned int)base);
                value = (int)((unsigned int)value / (unsigned int)base);
                ++digitCursor;
            } while (value != 0);
        }
        --digitCursor;
        if (digitCursor >= digits) {
            do {
                char ch = *digitCursor;
                if (ch < 10)
                    ch = ch + '0';
                else
                    ch = ch + 'W';
                *outputCursor = ch;
                --digitCursor;
                ++outputCursor;
            } while (digitCursor >= digits);
        }
        *outputCursor = 0;
        return output;
    }
}