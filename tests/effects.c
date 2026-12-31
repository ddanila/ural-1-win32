/* Exercise PCM and the bounded queue without a host sound card. */
#include "../src/sound.c"
Session run;
static int writes;
static MMRESULT WINAPI sink(HWAVEOUT h, LPWAVEHDR b, UINT size)
{
    (void)h;
    (void)size;
    b->dwFlags |= WHDR_INQUEUE;
    writes++;
    return 0;
}
static MMRESULT WINAPI ok(HWAVEOUT h)
{
    (void)h;
    return 0;
}
void message(const char *text) { (void)text; }
int main(void)
{
    unsigned event;
    int i, peak;
    BYTE block[SAMPLES];
    sound_event(SND_KEY);
    if (pending || sound_enabled())
        return 1;
    for (event = 1; event <= SND_TAPE; event *= 2) {
        synth(block, event, 0);
        peak = 0;
        for (i = 0; i < SAMPLES; i++)
            peak = max(peak, abs(block[i] - 128));
        if (!peak)
            return 2;
    }
    device = (HWAVEOUT)1;
    write_out = sink;
    close_out = reset_out = ok;
    for (i = 0; i < 20000; i++) {
        sound_event(SND_KEY | SND_PRINT);
        sound_tick();
    }
    if (writes != BLOCKS || pending != (SND_KEY | SND_PRINT))
        return 3;
    buffers[0].dwFlags = WHDR_DONE;
    sound_tick();
    if (writes != BLOCKS + 1 || pending)
        return 4;
    sound_close();
    if (sound_enabled())
        return 5;
    puts("Mechanical synthesis and bounded playback passed.");
    return 0;
}
