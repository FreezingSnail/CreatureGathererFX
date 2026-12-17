/*
 * Offline converter for the CreatureGathererFX compact FX music streams.
 *
 * Input: immutable authored 0xC1 streaming-loop score streams under
 *        data/music/source/ (C1 channel-command records).
 * Output: validated 0xD2 timer-ready register-pair streams under
 *         data/music/ (packed verbatim by cgfx-tools).
 *
 * The player no longer resolves notes, volume/modulation shadows or tempo at
 * runtime. Offline conversion resolves each C1 record's channel commands into
 * final oscillator-register bytes (mod, vol, phase_increment lo/hi per
 * channel) plus 0xFF tempo writes. C1 bitmap bits 4..7 are the documented
 * loop-mode restart mask; the local player has no active-channel gate, so
 * conversion uses the low-nibble command groups. Noise channel phase bytes
 * (offsets 14/15) are mutated by the real AVR mixer between ticks, so every
 * channel-3 phase reset writes both bytes explicitly, high byte (15) before
 * low byte (14), even when the commanded value equals the previous write.
 * Other unchanged bytes use last-value compression on the first linear pass;
 * the converter then checks the emitted stream against the authored C1 state
 * through the first loop wrap and rejects a loop whose entry depends on an
 * elided write or on a different preceding-iteration shadow.
 *
 * Output wire format (host validator tst/audio/music_catalog_test.cpp):
 *   byte 0      0xD2 magic
 *   u24 LE      loop_start_rel (record boundary; upper byte 0)
 *   records     <total length, even 2..64> <gap 0..0x7F> (offset,value)*
 *               offset 0..15 = flat osc_params_array byte; 0xFF = tempo (>0)
 *   0x00        END, the loop boundary, at the final stream byte
 *
 * Usage: convert-music <source-c1.bin> <output-d2.bin>
 */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_INPUT_BYTES 65540u
#define MAX_OUTPUT_BYTES 65536u

static const uint16_t noteTable[64] = {
    0,
    268,  284,  301,  319,  338,  358,  379,  401,  425,  451,  477,  506,
    536,  568,  601,  637,  675,  715,  758,  803,  851,  901,  955,  1011,
    1072, 1135, 1203, 1274, 1350, 1430, 1515, 1606, 1701, 1802, 1909, 2023,
    2143, 2271, 2406, 2549, 2700, 2861, 3031, 3211, 3402, 3604, 3819, 4046,
    4286, 4541, 4811, 5098, 5401, 5722, 6062, 6422, 6804, 7209, 7638, 8092,
    8573, 9083, 9623
};

static int fail(const char *path, const char *message)
{
    fprintf(stderr, "convert-music: %s: %s\n", path, message);
    return 1;
}

struct sim_state {
    uint8_t osc[16];
    uint8_t ch_vol[4];
    uint8_t ch_mod[4];
    uint8_t tempo;
};

/* Apply one authored C1 record with the local compact-player semantics. */
static int sim_c1_record(const uint8_t *data, size_t size, size_t pos,
                         struct sim_state *s, size_t *next)
{
    const uint8_t len = data[pos];
    if (len < 3 || len > 64 || pos + len > size) return -1;
    const uint8_t bitmap = data[pos + 2];
    if ((bitmap & 0x0F) == 0) return -1;
    size_t p = pos + 3;
    const size_t end = pos + len;
    for (uint8_t ch = 0; ch < 4; ++ch) {
        if (!(bitmap & (1u << ch))) continue;
        if (p >= end) return -1;
        const uint8_t glen = data[p++];
        if (glen == 0 || p + glen > end) return -1;
        const size_t gend = p + glen;
        while (p < gend) {
            const uint8_t id = data[p++];
            if (id < 64) {
                const uint16_t inc = noteTable[id];
                s->osc[ch * 4 + 2] = (uint8_t)(inc & 0xFF);
                s->osc[ch * 4 + 3] = (uint8_t)(inc >> 8);
                s->osc[ch * 4 + 1] = id ? s->ch_vol[ch] : 0;
                if (id) s->osc[ch * 4 + 0] = s->ch_mod[ch];
            } else if (id == 0x61) {
                s->osc[ch * 4 + 1] = 0;
            } else if (id == 0x72 || id == 0x74 || id == 0x76) {
                if (p >= gend) return -1;
                const uint8_t operand = data[p++];
                if (id == 0x72) {
                    if (operand < 8) return -1;
                    s->tempo = operand;
                } else if (id == 0x74) {
                    if (operand > 127) return -1;
                    s->ch_vol[ch] = operand;
                    s->osc[ch * 4 + 1] = operand;
                } else {
                    s->ch_mod[ch] = operand;
                    s->osc[ch * 4 + 0] = operand;
                }
            } else {
                return -1;
            }
        }
    }
    if (p != end) return -1;
    *next = end;
    return 0;
}

/* Apply one emitted D2 register-pair record. */
static int sim_d2_record(const uint8_t *out, size_t out_end, size_t pos,
                         struct sim_state *s, size_t *next)
{
    const uint8_t len = out[pos];
    if (len < 2 || (len & 1) || len > 64 || pos + len > out_end) return -1;
    size_t p = pos + 2;
    const size_t end = pos + len;
    while (p < end) {
        const uint8_t offset = out[p++];
        const uint8_t value = out[p++];
        if (offset == 0xFF) {
            if (!value) return -1;
            s->tempo = value;
        } else if (offset < 16) {
            s->osc[offset] = value;
        } else {
            return -1;
        }
    }
    *next = end;
    return 0;
}

/* Check that the emitted stream is state-equivalent to the authored stream
 * through one complete loop iteration after the first wrap. */
static int verify_loop_equivalence(const char *path,
                                   const uint8_t *data, size_t size,
                                   size_t loop_start,
                                   const uint8_t *out, size_t out_end,
                                   size_t new_loop_start)
{
    struct sim_state c1, d2;
    memset(&c1, 0, sizeof c1);
    memset(&d2, 0, sizeof d2);
    for (uint8_t ch = 0; ch < 4; ++ch) c1.ch_mod[ch] = 0x7F;
    c1.tempo = d2.tempo = 25;
    size_t sp = 4, dp = 4;
    int wraps = 0;
    while (wraps < 2) {
        if (sp < size && data[sp] == 0) {
            if (sp + 1 != size || dp > out_end || out[dp] != 0)
                return fail(path, "converted stream framing differs from authored C1 stream");
            sp = loop_start;
            dp = new_loop_start;
            ++wraps;
            continue;
        }
        if (sp >= size || dp > out_end || out[dp] == 0)
            return fail(path, "converted stream framing differs from authored C1 stream");
        size_t ns = 0, nd = 0;
        if (sim_c1_record(data, size, sp, &c1, &ns) != 0 ||
            sim_d2_record(out, out_end, dp, &d2, &nd) != 0)
            return fail(path, "internal conversion simulation failed");
        if (memcmp(c1.osc, d2.osc, sizeof c1.osc) != 0 ||
            c1.tempo != d2.tempo)
            return fail(path, "converted loop is not equivalent to the authored C1 stream "
                              "(elided register write or loop-dependent shadow)");
        sp = ns;
        dp = nd;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s source-c1.bin output-d2.bin\n", argv[0]);
        return 2;
    }
    const char *input_path = argv[1];
    const char *output_path = argv[2];

    FILE *input = fopen(input_path, "rb");
    if (!input) {
        fprintf(stderr, "convert-music: %s: %s\n", input_path, strerror(errno));
        return 1;
    }
    static uint8_t data[MAX_INPUT_BYTES];
    const size_t size = fread(data, 1, sizeof data, input);
    const int read_error = ferror(input);
    const int extra = fgetc(input);
    fclose(input);
    if (read_error || extra != EOF)
        return fail(input_path, "unreadable or larger than 65,540-byte C1 bound");
    if (size < 6)
        return fail(input_path, "too short for a C1 stream");
    if (data[0] != 0xC1)
        return fail(input_path, "not an authored 0xC1 stream (refusing already-converted or stale input)");
    if (data[3] != 0)
        return fail(input_path, "C1 loop_start_rel upper byte must be zero");
    const uint32_t loop_start =
        (uint32_t)data[1] | ((uint32_t)data[2] << 8);
    if (loop_start < 4 || loop_start >= size - 1)
        return fail(input_path, "C1 loop_start_rel outside record region");

    static uint8_t out[MAX_OUTPUT_BYTES];
    size_t out_pos = 4;
    uint8_t ch_vol[4] = {0, 0, 0, 0};
    uint8_t ch_mod[4] = {0x7F, 0x7F, 0x7F, 0x7F};
    uint8_t last_val[16] = {0};
    uint8_t valid[16] = {0};
    uint32_t new_loop_start = 0;
    int found_loop = 0;
    int found_end = 0;

    size_t pos = 4;
    while (pos < size) {
        const uint8_t len = data[pos];
        if (len == 0) {
            if (pos + 1 != size)
                return fail(input_path, "C1 END is not the final stream byte");
            found_end = 1;
            break;
        }
        if (pos == loop_start) {
            new_loop_start = (uint32_t)out_pos;
            found_loop = 1;
        }
        if (len < 3 || len > 64 || pos + len > size)
            return fail(input_path, "malformed C1 record length or framing");
        const uint8_t gap = data[pos + 1];
        if (gap >= 0x80)
            return fail(input_path, "C1 gap uses unsupported multi-byte form");
        const uint8_t bitmap = data[pos + 2];
        if ((bitmap & 0x0F) == 0)
            return fail(input_path, "C1 record has no channel group");

        uint8_t has[16] = {0};
        uint8_t val[16] = {0};
        uint8_t has_tempo = 0;
        uint8_t tempo = 0;
        size_t p = pos + 3;
        const size_t end = pos + len;
        for (uint8_t ch = 0; ch < 4; ++ch) {
            if (!(bitmap & (1u << ch))) continue;
            if (p >= end)
                return fail(input_path, "C1 record is missing a group length");
            const uint8_t glen = data[p++];
            if (glen == 0 || p + glen > end)
                return fail(input_path, "C1 group length is zero or overflows record");
            const size_t gend = p + glen;
            while (p < gend) {
                const uint8_t id = data[p++];
                if (id < 64) {
                    const uint16_t inc = noteTable[id];
                    val[ch * 4 + 2] = (uint8_t)(inc & 0xFF);
                    has[ch * 4 + 2] = 1;
                    val[ch * 4 + 3] = (uint8_t)(inc >> 8);
                    has[ch * 4 + 3] = 1;
                    val[ch * 4 + 1] = id ? ch_vol[ch] : 0;
                    has[ch * 4 + 1] = 1;
                    if (id) {
                        val[ch * 4 + 0] = ch_mod[ch];
                        has[ch * 4 + 0] = 1;
                    }
                } else if (id == 0x61) {
                    val[ch * 4 + 1] = 0;
                    has[ch * 4 + 1] = 1;
                } else if (id == 0x72 || id == 0x74 || id == 0x76) {
                    if (p >= gend)
                        return fail(input_path, "C1 command is missing its operand");
                    const uint8_t operand = data[p++];
                    if (id == 0x72) {
                        if (operand < 8)
                            return fail(input_path, "C1 SET_TEMPO operand is below the supported rate 8");
                        has_tempo = 1;
                        tempo = operand;
                    } else if (id == 0x74) {
                        if (operand > 127)
                            return fail(input_path, "C1 SET_VOLUME operand exceeds 127");
                        ch_vol[ch] = operand;
                        val[ch * 4 + 1] = operand;
                        has[ch * 4 + 1] = 1;
                    } else {
                        ch_mod[ch] = operand;
                        val[ch * 4 + 0] = operand;
                        has[ch * 4 + 0] = 1;
                    }
                } else {
                    return fail(input_path, "C1 record contains an unsupported command");
                }
            }
            if (p != gend)
                return fail(input_path, "C1 group length mismatch");
        }
        if (p != end)
            return fail(input_path, "C1 record has trailing bytes");

        uint8_t pairs[34];
        uint8_t np = 0;
        for (uint8_t r = 0; r < 16; ++r) {
            if (r == 14 || r == 15) continue;
            if (has[r] && (!valid[r] || last_val[r] != val[r])) {
                pairs[np * 2] = r;
                pairs[np * 2 + 1] = val[r];
                ++np;
                valid[r] = 1;
                last_val[r] = val[r];
            }
        }
        if (has[14] || has[15]) {
            /* Real mixer phase writes mutate both channel-3 phase bytes. Emit
             * both on every reset, high byte (offset 15) before low (14). */
            pairs[np * 2] = 15;
            pairs[np * 2 + 1] = val[15];
            ++np;
            pairs[np * 2] = 14;
            pairs[np * 2 + 1] = val[14];
            ++np;
            valid[14] = valid[15] = 1;
            last_val[14] = val[14];
            last_val[15] = val[15];
        }
        if (has_tempo) {
            pairs[np * 2] = 0xFF;
            pairs[np * 2 + 1] = tempo;
            ++np;
        }
        const uint8_t new_len = (uint8_t)(2 + np * 2);
        if (new_len > 64 || (new_len & 1) || out_pos + new_len + 1 > MAX_OUTPUT_BYTES)
            return fail(input_path, "converted record exceeds the D2 ring/length representation");
        if (out_pos > 0xFFFFu)
            return fail(input_path, "converted stream exceeds the 16-bit end representation");
        out[out_pos++] = new_len;
        out[out_pos++] = gap;
        if (np) {
            memcpy(out + out_pos, pairs, (size_t)np * 2);
            out_pos += (size_t)np * 2;
        }
        pos += len;
    }
    if (!found_end)
        return fail(input_path, "C1 stream has no final END byte");
    if (!found_loop)
        return fail(input_path, "C1 loop_start_rel is not a record boundary");
    if (new_loop_start == 0 || new_loop_start > 0xFFFFu ||
        new_loop_start >= out_pos)
        return fail(input_path, "converted loop offset is not representable");
    out[out_pos++] = 0x00;
    if (out_pos > MAX_OUTPUT_BYTES)
        return fail(input_path, "converted stream exceeds 65,536-byte D2 end bound");
    out[0] = 0xD2;
    out[1] = (uint8_t)(new_loop_start & 0xFF);
    out[2] = (uint8_t)((new_loop_start >> 8) & 0xFF);
    out[3] = 0;

    if (verify_loop_equivalence(input_path, data, size, loop_start,
                                out, out_pos - 1, new_loop_start) != 0)
        return 1;

    FILE *output = fopen(output_path, "wb");
    if (!output) {
        fprintf(stderr, "convert-music: %s: %s\n", output_path, strerror(errno));
        return 1;
    }
    if (fwrite(out, 1, out_pos, output) != out_pos || fclose(output) != 0) {
        remove(output_path);
        return fail(output_path, "failed to write converted stream");
    }
    return 0;
}
