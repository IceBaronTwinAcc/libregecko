//__BIGPEMU_SCRIPT_MODULE__
//__BIGPEMU_META_DESC__ "Read-only LibreGecko Jaguar SDK execution probe."

#include "bigpcrt.h"
#include "libregecko_probe_addresses.h"

static int frame_event = -1;
static unsigned frame_count;

static uint32_t probe_frame(const int32_t event, void *data) {
    (void)event;
    (void)data;
    if (++frame_count % 60 == 0) {
        uint32_t state[6];
        state[0] = bigpemu_jag_read32(LIBREGECKO_RESULT_ADDRESS);
        state[1] = bigpemu_jag_read16(LIBREGECKO_GPU_RESULT_ADDRESS);
        state[2] = bigpemu_jag_read16(LIBREGECKO_DSP_RESULT_ADDRESS);
        state[3] = bigpemu_jag_m68k_get_pc();
        state[4] = bigpemu_jag_read32(0xf02114);
        state[5] = bigpemu_jag_read32(0xf1a114);
        printf("LibreGecko probe: result=%u GPU=%u DSP=%u PC=%x GPUCTRL=%x DSPCTRL=%x\n", state[0], state[1], state[2],
               state[3], state[4], state[5]);
    }
    return 0;
}

void bigp_init() {
    frame_event = bigpemu_register_event_emu_thread_frame(bigpemu_get_module_handle(), probe_frame);
    printf("LibreGecko SDK execution probe loaded.\n");
}

void bigp_shutdown() {
    bigpemu_unregister_event(bigpemu_get_module_handle(), frame_event);
}
