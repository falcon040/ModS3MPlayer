/* Windows callback audio output for legacy libnspmod.
 * Native normalized float stereo for the player, with a legacy PCM16 callback
 * retained for compatibility tests. The FIR stage decimates to the output rate.
 *
 * The original OSS/8-bit output hard-clipped when several S3M voices
 * were mixed together. Keep the 32-bit channel accumulator, apply
 * conservative headroom and a peak-aware limiter BEFORE quantization.
 */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "dacio.h"

#define BLOCK_BYTES 8192U
/* Legacy scale: 8-bit +/-128 corresponds to 16-bit +/-32768.
 * See dacio.c: out8 = (mix * globalVolume / (64*64*128)) + 128.
 * Therefore out16 = mix * globalVolume / 2048.
 */
#define MIX_TO_PCM16 (1.0 / 2048.0)
#define NOMINAL_GAIN 0.75
#define PEAK_CEILING 30000.0
/* About 0.7 s release at ~20 ms decoder frames. Immediate attack. */
#define RELEASE_PER_FRAME 0.03

static DacioWriteFn writer;
static DacioCancelFn cancelFn;
static DacioChannelFn channelCallback;
static void *channelUser;
static void *writerUser;
static void *cancelUser;
static unsigned char buffer[BLOCK_BYTES];
static unsigned used;
static const i31 *incoming;
static i15x incomingLen;
static i15x globalVolume = 64 * 64;
static double limiterGain = NOMINAL_GAIN;
static int failed;
static int countingOnly;
static int floatOutput;
static uint64_t totalFrames;

void dacioSetCallbacks(DacioWriteFn write, void *wUser,
                       DacioCancelFn cancel, void *cUser)
{
    writer = write;
    writerUser = wUser;
    cancelFn = cancel;
    cancelUser = cUser;
}

void dacioSetChannelCallback(DacioChannelFn callback, void *user)
{
    channelCallback = callback;
    channelUser = user;
}

int dacioChannelCaptureEnabled(void)
{
    return !countingOnly && channelCallback != NULL && !dacioStopped();
}

void dacioChannelOut(const int16_t *samples, unsigned frames)
{
    if (dacioChannelCaptureEnabled() && samples && frames)
        channelCallback(samples, frames, channelUser);
}

void dacioConf(void)
{
    used = 0;
    failed = 0;
    globalVolume = 64 * 64;
    limiterGain = NOMINAL_GAIN;
    incoming = NULL;
    incomingLen = 0;
    countingOnly = 0;
    floatOutput = 0;
    totalFrames = 0;
}

void dacioSetFloatOutput(int enabled) { floatOutput = enabled != 0; }

void dacioSetCountingOnly(int enabled) { countingOnly = enabled != 0; }
uint64_t dacioFramesCounted(void) { return totalFrames; }

int dacioStopped(void) { return failed || (cancelFn && cancelFn(cancelUser)); }
int dacioFailed(void) { return failed; }

void dacioIncomingBuf(const i31 *source) { incoming = source; }
void dacioIncomingBufLen(i15x frames) { incomingLen = frames; }
void dacioGlobalVol(i15x value) { globalVolume = value; }

static void sendBlock(void)
{
    if (!used || dacioStopped()) { used = 0; return; }
    if (!writer || writer(buffer, used, writerUser) != 0) failed = 1;
    used = 0;
}

void dacioFlush(void) { sendBlock(); }

void dacioOut(void)
{
    int i;
    int sampleCount;
    double scale;
    double peak = 0.0;
    double target = NOMINAL_GAIN;

    if (dacioStopped() || incoming == NULL || incomingLen <= 0) return;
    totalFrames += (uint64_t)incomingLen;
    if (countingOnly) return;
    sampleCount = incomingLen * 2;
    scale = (double)globalVolume * MIX_TO_PCM16;

    /* Peak detection over the complete mixer frame (both channels). */
    for (i = 0; i < sampleCount; ++i) {
        double v = (double)incoming[i] * scale;
        if (v < 0.0) v = -v;
        if (v > peak) peak = v;
    }
    if (peak * target > PEAK_CEILING) target = PEAK_CEILING / peak;

    /* Instantly prevent overload, but restore volume gradually. */
    if (target < limiterGain) limiterGain = target;
    else limiterGain += (target - limiterGain) * RELEASE_PER_FRAME;

    for (i = 0; i < sampleCount; ++i) {
        double v = (double)incoming[i] * scale * limiterGain;
        int32_t out;
        if (v > PEAK_CEILING) v = PEAK_CEILING;
        if (v < -PEAK_CEILING) v = -PEAK_CEILING;
        if (floatOutput) {
            const float sample = (float)(v / 32768.0);
            memcpy(buffer + used, &sample, sizeof(sample));
            used += sizeof(sample);
        } else {
            /* Legacy callback, retained for compatibility tests. */
            out = (int32_t)(v + (v >= 0.0 ? 0.5 : -0.5));
            buffer[used++] = (unsigned char)(out & 0xff);
            buffer[used++] = (unsigned char)((out >> 8) & 0xff);
        }
        if (used == BLOCK_BYTES) {
            sendBlock();
            if (dacioStopped()) return;
        }
    }
}
