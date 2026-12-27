"""GDB helpers for inspecting the SDL OGC backend's actual DMA buffers."""

import gdb


def sdl_audio_device(handle):
    output = handle.cast(gdb.lookup_type("(anonymous namespace)::SdlPcmOutput").pointer()).dereference()
    device_id = int(output["id"])
    assert device_id > 0, "SDL PCM device did not open"
    device = gdb.parse_and_eval("'SDL_audio.c'::open_devices")[device_id - 1]
    assert int(device), "SDL PCM device is closed"
    device = device.dereference()
    assert int(device["spec"]["format"]) == 0x9010, "Expected signed big-endian 16-bit PCM"
    assert int(device["spec"]["channels"]) == 2, "Expected stereo PCM"
    assert int(device["spec"]["freq"]) == 22050, "Unexpected SDL mix rate"
    return device


def sdl_audio_buffers(handle):
    backend = gdb.lookup_static_symbol("OGCAUDIO_OpenDevice")
    assert backend, "SDL OGC audio backend is not linked"
    audio_type = gdb.lookup_type("struct SDL_PrivateAudioData", backend.symtab.static_block())
    buffers = sdl_audio_device(handle)["hidden"].cast(audio_type.pointer()).dereference()["dma_buffers"]
    assert buffers.type.range() == (0, 1), "Expected the reduced two-buffer SDL OGC queue"
    return bytes(gdb.selected_inferior().read_memory(buffers.address, buffers.type.sizeof))
