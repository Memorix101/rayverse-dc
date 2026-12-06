

#define FUNC_DIRECT_SOUND_CREATE(name) HRESULT WINAPI name(LPGUID lpGUID, LPDIRECTSOUND *ppDS, LPUNKNOWN pUnkOuter)
typedef FUNC_DIRECT_SOUND_CREATE(Func_DirectSoundCreate);

// Under MSVC 6 (for Win9x), compiling as C code is a bit annoying because you can only declare variables
// at the top of a block. However, we can still get the code to work by compiling as C++ using the /TP flag.
// To make this work, the code must be C/C++ agnostic and work as either C or C++
// DirectSound's virtual functions can be called as either C++ (using normal virtual functions)
// or as C (through explicitly accessing the virtual table using a lpVtbl member).
// In C mode, the 'self' pointer also has to be passed explicitly as a first parameter.
// Because the syntax is different, we'd like to have a wrapper that covers both use cases.

#ifdef __cplusplus
#define VFUNC(x, method) (x)->method
#define SELF(x)
#define CALL_NO_ARGS(x, method) (x)->method()
#else
#define VFUNC(x, method) (x)->lpVtbl->method
#define SELF(x) (x),
#define CALL_NO_ARGS(x, method) (x)->lpVtbl->method(x)
#endif


static void win32_init_dsound(HWND window, win32_sound_output_t* sound) {
	HMODULE dsound_library = LoadLibraryA("dsound.dll");
	if (dsound_library) {

		Func_DirectSoundCreate* DirectSoundCreate = (Func_DirectSoundCreate *)
				GetProcAddress(dsound_library, "DirectSoundCreate");
		if (DirectSoundCreate != NULL && SUCCEEDED(DirectSoundCreate(NULL, &sound->dsound, NULL))) {

			WAVEFORMATEX waveformat = {0};
			waveformat.wFormatTag = WAVE_FORMAT_PCM;
			waveformat.nChannels = 2;
			waveformat.wBitsPerSample = 16;
			waveformat.nBlockAlign = (waveformat.nChannels * waveformat.wBitsPerSample) / 8;
			waveformat.nSamplesPerSec = sound->samples_per_second;
			waveformat.nAvgBytesPerSec = waveformat.nSamplesPerSec * waveformat.nBlockAlign;
			waveformat.cbSize = 0;

			if (SUCCEEDED(VFUNC(sound->dsound, SetCooperativeLevel) (SELF(sound->dsound) window, DSSCL_PRIORITY))) {
				// "create" a primary buffer
				DSBUFFERDESC buffer_description = {0};
				buffer_description.dwSize = sizeof(buffer_description);
				buffer_description.dwFlags = DSBCAPS_PRIMARYBUFFER; // TODO: DSBCAPS_GLOBALFOCUS?
				IDirectSoundBuffer* primary_buffer;

				// NOTE: this is NOT a true buffer, just a handle to the actual sound device
				// so that we can set the correct waveformat!
				if (SUCCEEDED(VFUNC(sound->dsound, CreateSoundBuffer) (SELF(sound->dsound) &buffer_description, &primary_buffer, 0))) {
					if (SUCCEEDED(VFUNC(primary_buffer, SetFormat) (SELF(primary_buffer) &waveformat))) {
						OutputDebugStringA("Primary buffer format was set\n");
					} else {
						// TODO: diagnostic
					}
				}

			} else {
				// TODO: diagnostic (SetCooperativeLevel failed)
			}

			// "create" a secondary buffer
			DSBUFFERDESC secondary_buffer_description = {0};
			secondary_buffer_description.dwSize = sizeof(secondary_buffer_description);
			secondary_buffer_description.dwFlags = DSBCAPS_GETCURRENTPOSITION2;
			secondary_buffer_description.dwBufferBytes = sound->secondary_buffer_size;
			secondary_buffer_description.lpwfxFormat = &waveformat;

			if (SUCCEEDED(VFUNC(sound->dsound, CreateSoundBuffer) (SELF(sound->dsound) &secondary_buffer_description, &sound->secondary_buffer, 0))) {
				OutputDebugStringA("Secondary buffer format was created successfully\n");
			}



		} else {
			// TODO: diagnostic (DirectSoundCreate failed)
		}
	} else {
		// TODO: diagnostic (failed to load dsound.dll)
	}

}

// An empty source clears the ring while stopped. Normal refills only hold the
// DirectSound lock for the copy; OGG decoding and mixing happen beforehand.
static HRESULT win32_write_sound(win32_sound_output_t* sound, DWORD offset, DWORD bytes, const u8* source) {
    IDirectSoundBuffer* buffer = sound->secondary_buffer;
    void* first;
    void* second;
    DWORD first_size, second_size;
    HRESULT result = VFUNC(buffer, Lock)(SELF(buffer) offset, bytes, &first, &first_size, &second, &second_size, 0);
    if (FAILED(result)) {
        return result;
    }
    if (source) {
        memcpy(first, source, first_size);
        if (second_size) memcpy(second, source + first_size, second_size);
    } else {
        memset(first, 0, first_size);
        if (second_size) memset(second, 0, second_size);
    }
    return VFUNC(buffer, Unlock)(SELF(buffer) first, first_size, second, second_size);
}

static bool win32_reset_sound_buffer(win32_sound_output_t* sound) {
    IDirectSoundBuffer* buffer = sound->secondary_buffer;
    DWORD status;
    if (FAILED(VFUNC(buffer, GetStatus)(SELF(buffer) &status))) return false;
    if ((status & DSBSTATUS_BUFFERLOST) && FAILED(CALL_NO_ARGS(buffer, Restore))) return false;
    if (FAILED(CALL_NO_ARGS(buffer, Stop))) return false;
    if (FAILED(VFUNC(buffer, SetCurrentPosition)(SELF(buffer) 0))) return false;
    return SUCCEEDED(win32_write_sound(sound, 0, sound->secondary_buffer_size, NULL));
}

static bool win32_get_sound_cursors(win32_sound_output_t* sound, s64* safe_write_frame) {
    DWORD play, write;
    IDirectSoundBuffer* buffer = sound->secondary_buffer;
    if (FAILED(VFUNC(buffer, GetCurrentPosition)(SELF(buffer) &play, &write))) return false;

    s64 now = get_clock();
    // The ring is one second long. After a full revolution the modulo cursors
    // cannot tell us how much data was consumed; re-prime the stream.
    if (now - sound->cursor_clock >= performance_counter_frequency) return false;
    sound->cursor_clock = now;
    u32 align = sound->bytes_per_sample;
    u32 ring_bytes = sound->secondary_buffer_size;
    s64 ring_frames = ring_bytes / align;
    s64 previous = sound->play_frame % ring_frames;
    sound->play_frame += (play / align + ring_frames - previous) % ring_frames;
    DWORD committed_bytes = (write + ring_bytes - play) % ring_bytes;
    *safe_write_frame = sound->play_frame + (play % align + committed_bytes + align - 1) / align;
    return true;
}

void win32_produce_sound_for_frame(app_state_t* app_state) {
    win32_sound_output_t* sound = &app_state->win32.sound_output;
    IDirectSoundBuffer* buffer = sound->secondary_buffer;
    if (!buffer) return;

    u32 align = sound->bytes_per_sample;
    s64 ring_frames = sound->secondary_buffer_size / align;
    // Keep two game ticks beyond the device's safe write cursor (40 ms at
    // 50 Hz). This covers an alternating two/three-refresh cadence at 120 Hz.
    // The debug frequency slider also allows very slow ticks. The frame
    // limiter services audio during those waits at least once per 20 ms sleep.
    s64 hz = MAX(app_state->target_game_hz, 50);
    s64 lead = (2 * sound->samples_per_second + hz - 1) / hz;
    s64 safe = 0;
    if (sound->playing && !win32_get_sound_cursors(sound, &safe)) sound->playing = false;
    if (!sound->playing) {
        if (!win32_reset_sound_buffer(sound)) return;
        sound->play_frame = 0;
        sound->next_write_frame = 0;
    }

    s64 start = MAX(sound->next_write_frame, safe);
    s64 end = MIN(safe + lead, sound->play_frame + ring_frames - 1);
    if (start >= end) return;
    u32 frames = (u32)(end - start);
    // On a failed lock/unlock/play we re-prime with the same mixed PCM.
    // The mixer advances the voices and decoder, so do not generate it twice.
    frames = MAX(frames, sound->pending_frames);
    game_sound_buffer_t mix = app_state->game.sound_buffer;
    if (frames > sound->pending_frames) {
        mix.samples += 2 * sound->pending_frames;
        mix.sample_count = frames - sound->pending_frames;
        game_get_sound_samples(&mix);
        sound->pending_frames = frames;
    }

    if (sound->playing) {
        // Decoding may have stalled. Never lock bytes the driver has since claimed.
        if (!win32_get_sound_cursors(sound, &safe)) {
            sound->playing = false;
            return;
        }
        start = MAX(start, safe);
        if (start + frames > sound->play_frame + ring_frames - 1) {
            sound->playing = false;
            return;
        }
    }
    DWORD offset = (DWORD)(start % ring_frames) * align;
    if (FAILED(win32_write_sound(sound, offset, frames * align, (const u8*)app_state->game.sound_buffer.samples))) {
        sound->playing = false;
        return;
    }
    if (!sound->playing) {
        if (FAILED(VFUNC(buffer, Play)(SELF(buffer) 0, 0, DSBPLAY_LOOPING))) return;
        sound->cursor_clock = get_clock();
        sound->playing = true;
    }
    sound->next_write_frame = start + frames;
    sound->pending_frames = 0;
}
