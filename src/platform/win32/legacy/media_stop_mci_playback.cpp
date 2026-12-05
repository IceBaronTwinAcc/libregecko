extern "C" {
    extern int DAT_00454FC8;
    extern int DAT_004626A8;
    GEX_WINIMPORT unsigned int GEX_WINAPI mciSendCommandA(unsigned int, unsigned int, unsigned int, unsigned int);
}

extern "C" void media_stop_mci_playback()
{
    if (DAT_00454FC8 > 8) return;
    int result;
    mciSendCommandA(DAT_004626A8, 0x840, 0x10000, (unsigned int)(unsigned long)&result);
}
