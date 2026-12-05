#include <cstddef>
#include <cstdint>
#include <cstring>

extern "C" char *text_format_integer(unsigned long value, char *buffer, int base);
extern "C" void vsprintf_compat(char *textBuffer, const char *text, const std::uintptr_t *argumentCursor) {
    std::size_t outputPosition = 0;
    std::size_t formatPosition = 0;
    char conversionBuffer[16];
    while (text[formatPosition]) {
        if (text[formatPosition] != '%') {
            textBuffer[outputPosition++] = text[formatPosition++];
            continue;
        }
        ++formatPosition;
        char left = 0;
        char zero = 0;
        char width = 0;
        if (text[formatPosition] == '-') {
            left = 1;
            ++formatPosition;
        }
        if (text[formatPosition] == '0') {
            zero = 1;
            ++formatPosition;
        }
        while (text[formatPosition] >= '0' && text[formatPosition] <= '9') {
            width = (char)(width * 10 + text[formatPosition] - '0');
            ++formatPosition;
        }
        while (text[formatPosition] == 'N' || text[formatPosition] == 'F' || text[formatPosition] == 'h' ||
               text[formatPosition] == 'l' || text[formatPosition] == 'L')
            ++formatPosition;
        char spec = text[formatPosition++];
        char *value;
        if (spec == 'c') {
            conversionBuffer[0] = (char)*argumentCursor;
            conversionBuffer[1] = 0;
            value = conversionBuffer;
        } else if (spec == 's') {
            value = reinterpret_cast<char *>(*argumentCursor);
        } else {
            value = text_format_integer(*argumentCursor, conversionBuffer, spec == 'x' ? 16 : 10);
        }
        ++argumentCursor;
        std::size_t len = std::strlen(value);
        if (width == 0 || len >= (unsigned char)width) {
            std::strcpy(textBuffer + outputPosition, value);
            outputPosition += len;
        } else {
            std::size_t padding = (unsigned char)width - len;
            char pad = zero ? '0' : ' ';
            if (left) {
                std::strcpy(textBuffer + outputPosition, value);
                outputPosition += len;
                for (std::size_t i = 0; i < padding; ++i)
                    textBuffer[outputPosition++] = pad;
            } else {
                for (std::size_t i = 0; i < padding; ++i)
                    textBuffer[outputPosition++] = pad;
                std::strcpy(textBuffer + outputPosition, value);
                outputPosition += len;
            }
        }
    }
    textBuffer[outputPosition] = 0;
}
