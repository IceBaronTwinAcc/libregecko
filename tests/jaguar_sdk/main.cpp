#include <jaguar.h>

static_assert(sizeof(int) == 4 && sizeof(long) == 4 && sizeof(void *) == 4);
static_assert(__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__);

template <typename... Values> constexpr unsigned long sum(Values... values) {
    return (0UL + ... + values);
}

extern "C" {
extern const unsigned long libregecko_rom_words[4] = {7, 14, 21, 28};
volatile unsigned long libregecko_data = 3;
volatile unsigned long libregecko_result;
extern volatile unsigned short gpu_result;
extern volatile unsigned short dsp_result;
unsigned long libregecko_c_probe(unsigned long value);
}

int main() {
    jag_gpu_start();
    jag_core_wait(JAG_GPU_BASE);
    jag_dsp_start();
    jag_core_wait(JAG_DSP_BASE);
    libregecko_result = libregecko_c_probe(libregecko_rom_words[libregecko_data & 3]) + gpu_result + dsp_result;
    return libregecko_result == sum(4UL, 22UL, 22UL) ? 0 : 1;
}
