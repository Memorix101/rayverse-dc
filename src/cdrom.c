

// 2A6C4
void CdromStopSelectedDrive(void) {
    is_ogg_playing = false;
#ifdef _arch_dreamcast
    dc_music_stop();
#endif
}
