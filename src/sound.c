/* Illustrative mechanisms, generated in short blocks. No recordings or
   machine timing decisions live here. The window timer owns the device. */
#include "session.h"
#include <mmsystem.h>

enum { SAMPLES = 384, BLOCKS = 3 };
static HMODULE module;
static HWAVEOUT device;
static MMRESULT(WINAPI *open_out)(LPHWAVEOUT, UINT, LPCWAVEFORMATEX, DWORD_PTR, DWORD_PTR, DWORD);
static MMRESULT(WINAPI *prepare)(HWAVEOUT, LPWAVEHDR, UINT);
static MMRESULT(WINAPI *write_out)(HWAVEOUT, LPWAVEHDR, UINT);
static MMRESULT(WINAPI *reset_out)(HWAVEOUT);
static MMRESULT(WINAPI *unprepare)(HWAVEOUT, LPWAVEHDR, UINT);
static MMRESULT(WINAPI *close_out)(HWAVEOUT);
static WAVEHDR buffers[BLOCKS];
static BYTE samples[BLOCKS][SAMPLES];
static unsigned pending, index_out, prepared;
static int motor;
int sound_enabled(void) { return device != NULL; }
void sound_event(unsigned event)
{
    if (device)
        pending |= event;
}
void sound_close(void)
{
    pending = index_out = 0;
    motor = 0;
    if (device) {
        reset_out(device);
        while (prepared)
            unprepare(device, &buffers[--prepared], sizeof(WAVEHDR));
        close_out(device);
        device = NULL;
    }
    if (module) {
        FreeLibrary(module);
        module = NULL;
    }
}
int sound_open(void)
{
    WAVEFORMATEX format;
    HWAVEOUT output = NULL;
    char path[MAX_PATH];
    UINT len;
    if (device)
        return 1;
    len = GetSystemDirectory(path, sizeof path);
    if (!len || len + sizeof "\\WINMM.DLL" > sizeof path)
        return 0;
    strcpy(path + len, "\\WINMM.DLL");
    module = LoadLibrary(path);
    if (!module)
        return 0;
#define LOAD(f, name)                                                                              \
    if (!(f = (void *)GetProcAddress(module, name)))                                               \
    goto fail
    LOAD(open_out, "waveOutOpen");
    LOAD(prepare, "waveOutPrepareHeader");
    LOAD(unprepare, "waveOutUnprepareHeader");
    LOAD(write_out, "waveOutWrite");
    LOAD(reset_out, "waveOutReset");
    LOAD(close_out, "waveOutClose");
#undef LOAD
    memset(&format, 0, sizeof format);
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = format.nBlockAlign = 1;
    format.nSamplesPerSec = format.nAvgBytesPerSec = 11025;
    format.wBitsPerSample = 8;
    if (open_out(&output, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL))
        goto fail;
    device = output;
    memset(buffers, 0, sizeof buffers);
    for (prepared = 0; prepared < BLOCKS; prepared++) {
        WAVEHDR *b = buffers + prepared;
        b->lpData = (LPSTR)samples[prepared];
        b->dwBufferLength = SAMPLES;
        if (prepare(device, b, sizeof *b))
            goto fail;
    }
    return 1;
fail:
    sound_close();
    return 0;
}

/* Integer noise and short decaying impulses, unsigned 8-bit mono. */
static int impact(int age, int duration, int noise)
{
    return age >= 0 && age < duration ? noise * (duration - age) / duration : 0;
}
static void synth(BYTE *out, unsigned events, int moving)
{
    static unsigned seed = 827, rotation;
    static int low;
    int i;
    for (i = 0; i < SAMPLES; i++) {
        int n, v = 0;
        seed = 1664525u * seed + 1013904223u;
        n = (int)(seed >> 24) - 128;
        low += (n - low) / 4;
        if (events & SND_KEY)
            v += impact(i, 95, n - low) / 3;
        if (events & SND_LEVER)
            v += impact(i, 70, n) / 2 + impact(i - 140, 94, n - low) / 3;
        if (events & SND_RELAY)
            v += impact(i, 225, low) + impact(i - 250, 100, n) / 3;
        if (events & SND_PRINT)
            v += impact(i, 180, n) / 2 + impact(i - 191, 150, n) / 3;
        if (events & SND_FEED)
            v += impact(i % 92, 74, low);
        if (moving || (events & SND_TAPE)) {
            int hum = (int)(rotation % 156);
            int level = moving ? SAMPLES : SAMPLES - i;
            v += (low / 3 + (abs(hum - 78) - 39) / 6) * level / SAMPLES;
            rotation++;
        }
        out[i] = (BYTE)(128 + min(127, max(-127, v)));
    }
}
void sound_tick(void)
{
    WAVEHDR *b;
    int moving;
    if (!device)
        return;
    moving = run.cpu.device && !run.cpu.stop && !run.cpu.seeking &&
             run.cpu.elapsed > run.cpu.tape_started + run.cpu.lag[run.cpu.device != URAL1_PUNCH];
    if (motor != moving)
        pending |= SND_TAPE;
    motor = moving;
    if (!pending && !moving)
        return;
    b = buffers + index_out;
    if (b->dwFlags & WHDR_INQUEUE)
        return;
    synth(samples[index_out], pending, moving);
    pending = 0;
    index_out = (index_out + 1) % BLOCKS;
    if (write_out(device, b, sizeof *b)) {
        sound_close();
        message("Sound output stopped. Check the audio device.");
    }
}
