#ifndef ASB_MICROPHONE_LINK_H
#define ASB_MICROPHONE_LINK_H

#include <stddef.h>
#include <stdint.h>

// Stream framing v1: ASMC, version (1), reserved (0), LE16 frame count,
// then signed little-endian 48 kHz mono PCM16. One frame is one sample.
// Callbacks must perform bounded I/O on a dedicated worker (not the audio
// callback); return zero on disconnect, cancellation, timeout or error.
// Tear down the stream on a false result, including after a partial write.
enum { ASB_MIC_LINK_MAX_FRAMES = 960 };
typedef size_t (*AsbMicLinkWrite)(void *, const uint8_t *, size_t);
typedef size_t (*AsbMicLinkRead)(void *, uint8_t *, size_t);

static inline bool mic_link_write(AsbMicLinkWrite write, void *ctx,
                                  const int16_t *samples, size_t frames)
{
    if (!write || !frames || frames > ASB_MIC_LINK_MAX_FRAMES) return false;
    uint8_t packet[8 + 2 * ASB_MIC_LINK_MAX_FRAMES] = {
        'A', 'S', 'M', 'C', 1, 0,
        (uint8_t)frames, (uint8_t)(frames >> 8)
    };
    for (size_t i = 0; samples && i < frames; ++i) {
        const uint16_t s = (uint16_t)samples[i];
        packet[8 + i * 2] = (uint8_t)s;
        packet[9 + i * 2] = (uint8_t)(s >> 8);
    }
    const size_t total = 8 + frames * 2;
    for (size_t pos = 0; pos < total;) {
        const size_t n = write(ctx, packet + pos, total - pos);
        if (!n || n > total - pos) return false;
        pos += n;
    }
    return true;
}

static inline bool mic_link_read_exact(AsbMicLinkRead read, void *ctx,
                                       uint8_t *bytes, size_t count)
{
    for (size_t pos = 0; pos < count;) {
        const size_t n = read(ctx, bytes + pos, count - pos);
        if (!n || n > count - pos) return false;
        pos += n;
    }
    return true;
}

// The caller provides room for ASB_MIC_LINK_MAX_FRAMES samples.
// No samples are delivered on an invalid header or truncated payload.
static inline bool mic_link_read(AsbMicLinkRead read, void *ctx,
                                 int16_t *samples, size_t *frames)
{
    if (!frames) return false;
    *frames = 0;
    uint8_t header[8];
    if (!read || !samples || !mic_link_read_exact(read, ctx, header, sizeof header))
        return false;
    const size_t count = (size_t)header[6] | ((size_t)header[7] << 8);
    if (header[0] != 'A' || header[1] != 'S' || header[2] != 'M' || header[3] != 'C' ||
        header[4] != 1 || header[5] != 0 || !count || count > ASB_MIC_LINK_MAX_FRAMES)
        return false;

    uint8_t pcm[2 * ASB_MIC_LINK_MAX_FRAMES];
    if (!mic_link_read_exact(read, ctx, pcm, count * 2)) return false;
    for (size_t i = 0; i < count; ++i) {
        const int value = pcm[i * 2] | ((int)pcm[i * 2 + 1] << 8);
        samples[i] = (int16_t)(value > 32767 ? value - 65536 : value);
    }
    *frames = count;
    return true;
}
#endif
