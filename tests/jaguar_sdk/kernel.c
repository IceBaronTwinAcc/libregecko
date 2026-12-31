volatile unsigned short input = 7;
volatile unsigned short result;

int main(void) {
    result = (unsigned short)(input * 3u + 1u);
    return 0;
}
