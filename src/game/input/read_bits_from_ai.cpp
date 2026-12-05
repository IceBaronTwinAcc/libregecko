extern "C" {
extern int (*gInputReadCallback)(int, int, int, int, int *, int, int);

int ReadBitsFromAI(int controllerIndex) {
    int result = 0;
    if (gInputReadCallback != 0) {
        gInputReadCallback(controllerIndex, 0, 0, 0, &result, 0, 0);
    }
    return result;
}
}
