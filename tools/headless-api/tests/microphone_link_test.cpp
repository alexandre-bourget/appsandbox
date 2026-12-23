#include "../../../src/core/microphone_link.h"
#include <algorithm>
#include <cassert>
#include <cstring>
#include <vector>

struct Wire {
    std::vector<uint8_t> bytes;
    size_t read = 0;
};
static size_t write_short(void *ctx, const uint8_t *p, size_t n) {
    auto &w = *static_cast<Wire *>(ctx);
    n = std::min(n, size_t{3});
    w.bytes.insert(w.bytes.end(), p, p + n);
    return n;
}
static size_t read_short(void *ctx, uint8_t *p, size_t n) {
    auto &w = *static_cast<Wire *>(ctx);
    n = std::min({n, size_t{2}, w.bytes.size() - w.read});
    if (n) std::memcpy(p, w.bytes.data() + w.read, n);
    w.read += n;
    return n;
}
int main() {
    Wire w;
    const int16_t input[]{-32768, 0, 32767};
    assert(mic_link_write(write_short, &w, input, 3));
    assert(w.bytes[8] == 0 && w.bytes[9] == 0x80);
    int16_t out[ASB_MIC_LINK_MAX_FRAMES]{};
    size_t frames = 0;
    assert(mic_link_read(read_short, &w, out, &frames));
    assert(frames == 3 && std::equal(input, input + 3, out));

    Wire silence;
    assert(mic_link_write(write_short, &silence, nullptr, 3));
    assert(mic_link_read(read_short, &silence, out, &frames));
    assert(frames == 3 && out[0] == 0 && out[2] == 0);

    const uint8_t invalid[][8] = {
        {'N','O','P','E',1,0,1,0},
        {'A','S','M','C',2,0,1,0},
        {'A','S','M','C',1,1,1,0},
        {'A','S','M','C',1,0,0,0},
        {'A','S','M','C',1,0,255,255},
    };
    for (const auto &header : invalid) {
        Wire bad;
        bad.bytes.assign(header, header + 8);
        frames = 123;
        assert(!mic_link_read(read_short, &bad, out, &frames) && frames == 0);
    }
    w.read = 0;
    w.bytes.pop_back();
    assert(!mic_link_read(read_short, &w, out, &frames) && frames == 0);
    assert(!mic_link_write(write_short, &w, input, ASB_MIC_LINK_MAX_FRAMES + 1));
    return 0;
}
