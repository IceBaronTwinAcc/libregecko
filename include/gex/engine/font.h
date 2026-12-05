#pragma once

struct GexFont {
    void *graphics;
    unsigned char *data;
    unsigned char first;
    unsigned char last;
    int spacing;
};
