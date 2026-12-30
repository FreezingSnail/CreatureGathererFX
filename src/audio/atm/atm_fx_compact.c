/*
 * atm_fx_compact.c - specialized compact directly-consumed FX music stream for
 * the CreatureGathererFX local ATMlib2FX fork (derived from upstream
 * ATMlib2FX-hlh.5/.9/.16; see README.md and LICENSE).
 *
 * This file is #included by src/atm_synth.c (after the static effect/command
 * helpers and after src/cmd_parse.c) when ATM_HAS_FX_COMPACT == 1. The whole
 * body is guarded so a standalone compile produces nothing, exactly like
 * cmd_parse.c.
 *
 * Only the validated stream shape in atm_fx_compact.h is accepted: 0xD2
 * register-write streaming loops with 16-bit relative end/loop positions,
 * single-byte gaps and even records 2..64 bytes of (offset,value) pairs.
 * tst/audio/music_catalog_test.cpp enforces the authoring constraints on every
 * packed song; the timer enforces the measured stale-cart/write guards.
 */
#ifdef ATM_FX_COMPACT_IMPL

#define ATM_FX_COMPACT_MASK (ATM_FX_COMPACT_RING - 1)

/* Replacement/pause critical sections. The timer consumer and the foreground
 * control API share the ring descriptor; the control API runs its mutation
 * between complete ticks. On AVR use an interrupt-restoring atomic block; on a
 * host build (the trace harnesses) the single-threaded shim needs nothing. */
#if defined(__AVR__)
#include <util/atomic.h>
#define ATM_FX_COMPACT_ATOMIC ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
#else
#define ATM_FX_COMPACT_ATOMIC if (1)
#endif

struct atm_fx_compact_state atm_fx_compact_state;

#if ATM_FX_COMPACT_SFX
static void atm_fx_compact_channels_init(void)
{
	for (uint8_t n = 0; n < OSC_CH_COUNT; n++) {
		struct atm_channel_state *ch = &channels[n];
		memset(ch, 0, sizeof(*ch));
		ch->mod = 0x7F;
		ch->dst_osc_params = &osc_params_array[n];
	}
}
#endif

static uint8_t atm_fx_compact_error_stop(const uint8_t code)
{
	atm_fx_compact_state.error = code;
	atm_fx_compact_stop();
	return 0;
}

/* Apply one validated timer-ready register record. Pairs are (offset,value)
 * where offset indexes a byte of osc_params_array, or 0xFF writes the tempo.
 * Offline packing resolves notes, volume and mod shadows into final bytes.
 * Noise phase reset offsets 15/14 must be an adjacent high-then-low pair and
 * are published together: the sample ISR can run with interrupts enabled
 * during this music callback and mutate channel-3 phase bytes between ticks. */
static uint8_t atm_fx_compact_apply_record(uint8_t pos, const uint8_t len)
{
	uint8_t *const osc = (uint8_t *)osc_params_array;
	while (pos < len) {
		const uint8_t idx = (uint8_t)(
			atm_fx_compact_state.head + pos) & ATM_FX_COMPACT_MASK;
		const uint8_t offset = atm_fx_compact_state.buf[idx];
		const uint8_t value = atm_fx_compact_state.buf[idx + 1];
		pos = (uint8_t)(pos + 2);
		if (offset == 0xFF) {
			if (!value) {
				return atm_fx_compact_error_stop(1);
			}
			atmlib_state.tick_rate = value;
			osc_set_tick_rate(0, value);
		} else if (offset < 14) {
			osc[offset] = value;
		} else if (offset == 15 && pos < len) {
			const uint8_t low_idx = (uint8_t)(
				atm_fx_compact_state.head + pos) &
				ATM_FX_COMPACT_MASK;
			if (atm_fx_compact_state.buf[low_idx] != 14) {
				return atm_fx_compact_error_stop(1);
			}
			const uint8_t low = atm_fx_compact_state.buf[low_idx + 1];
			pos = (uint8_t)(pos + 2);
			ATM_FX_COMPACT_ATOMIC {
				osc[15] = value;
				osc[14] = low;
			}
		} else {
			return atm_fx_compact_error_stop(1);
		}
	}
	return 1;
}

/* Refill the ring as far as the stream allows, directly into the ring. The
 * producer is foreground only; the timer never calls this. Validated streaming
 * loops stop fetching at the final END byte and wrap to the loop start. */
static void atm_fx_compact_fill(void)
{
	for (;;) {
		const uint8_t used = (uint8_t)(
			atm_fx_compact_state.tail - atm_fx_compact_state.head);
		const uint8_t space = (uint8_t)(ATM_FX_COMPACT_RING - used);
		if (space == 0) {
			break;
		}
		if (atm_fx_compact_state.next_offset ==
		    atm_fx_compact_state.stream_end) {
			/* END stays out of the ring; the timer only sees records. */
			atm_fx_compact_state.next_offset =
				atm_fx_compact_state.loop_start;
		}

		const uint8_t off =
			(uint8_t)(atm_fx_compact_state.tail & ATM_FX_COMPACT_MASK);
		uint8_t n = (uint8_t)(ATM_FX_COMPACT_RING - off);
		if (n > space) {
			n = space;
		}
		if (n > ATM_FX_COMPACT_CHUNK) {
			n = ATM_FX_COMPACT_CHUNK;
		}
		const uint16_t rem = (uint16_t)(
			atm_fx_compact_state.stream_end -
			atm_fx_compact_state.next_offset);
		if (rem < n) {
			n = (uint8_t)rem;
		}

		atm_fx_compact_fetch(
			atm_fx_compact_state.stream_base +
			(uint32_t)atm_fx_compact_state.next_offset,
			&atm_fx_compact_state.buf[off], n);

		/* Publish: the buffer writes must be visible before tail advances. */
		__asm__ __volatile__("" ::: "memory");
		atm_fx_compact_state.tail =
			(uint8_t)(atm_fx_compact_state.tail + n);
		atm_fx_compact_state.next_offset += n;
	}
}

static void atm_fx_compact_tick_handler(uint8_t cb_index, void *priv)
{
	(void)cb_index;
	(void)priv;

#if ATM_FX_COMPACT_DIAG
	if (atm_fx_compact_state.service_gap != 0xFFFF) {
		atm_fx_compact_state.service_gap++;
	}
	if (atm_fx_compact_state.service_gap >
	    atm_fx_compact_state.max_service_gap) {
		atm_fx_compact_state.max_service_gap =
			atm_fx_compact_state.service_gap;
	}
	if (atm_fx_compact_state.ticks != 0xFFFF) {
		atm_fx_compact_state.ticks++;
	}
#endif

	if (!atm_fx_compact_state.active) {
		osc_set_tick_callback(0, NULL, NULL);
		return;
	}
	if (atm_fx_compact_state.paused) {
		/* Position/live state must not advance while paused. */
		return;
	}

	const uint8_t gap = atm_fx_compact_state.gap;
	if (gap != 0) {
		atm_fx_compact_state.gap = (uint8_t)(gap - 1);
		return;
	}

	/* Pass tick. Records with gap 0 share this tick (extra passes). */
	for (;;) {
		const uint8_t avail = (uint8_t)(
			atm_fx_compact_state.tail - atm_fx_compact_state.head);
		if (!avail) {
#if ATM_FX_COMPACT_DIAG
			atm_fx_compact_state.underruns++;
#endif
			return; /* freeze: no effect or tick state advances */
		}
		const uint8_t head_idx = (uint8_t)atm_fx_compact_state.head &
			ATM_FX_COMPACT_MASK;
		const uint8_t rec_len = atm_fx_compact_state.buf[head_idx];
		if (rec_len < 2 || (rec_len & 1) ||
		    rec_len > ATM_FX_COMPACT_RING) {
			atm_fx_compact_error_stop(2);
			return;
		}
		if (avail < rec_len) {
#if ATM_FX_COMPACT_DIAG
			atm_fx_compact_state.underruns++;
#endif
			return; /* freeze: no effect or tick state advances */
		}

		const uint8_t next_gap = atm_fx_compact_state.buf[head_idx + 1];
		if (!atm_fx_compact_apply_record(2, rec_len)) {
			return;
		}
		atm_fx_compact_state.head =
			(uint8_t)(atm_fx_compact_state.head + rec_len);

#if ATM_FX_COMPACT_DIAG
		if (rec_len > atm_fx_compact_state.max_record) {
			atm_fx_compact_state.max_record = rec_len;
		}
		{
			const uint16_t w =
				(uint16_t)atm_fx_compact_state.window + rec_len;
			atm_fx_compact_state.window =
				w > 0xFF ? 0xFF : (uint8_t)w;
		}
		if (atm_fx_compact_state.window >
		    atm_fx_compact_state.max_window) {
			atm_fx_compact_state.max_window =
				atm_fx_compact_state.window;
		}
#endif

		if (next_gap) {
			atm_fx_compact_state.gap = (uint8_t)(next_gap - 1);
			return;
		}
	}
}

/* ------------------------------------------------------------------------- */
#if ATM_FX_COMPACT_SFX
/* Byte length of one command, matching the original encoding. */
static uint8_t atm_fx_compact_cmd_bytes(const uint8_t id)
{
	if (id < ATM_CMD_BLK_DELAY)       return 1;
	if (id < ATM_CMD_BLK_IMMEDIATE)   return 1;
	if (id < ATM_CMD_BLK_1_PARAMETER) return 1;
	if (id < ATM_CMD_BLK_N_PARAMETER) return 2;
	return (uint8_t)(1 + (((id >> 4) & 0x07) + 1));
}

/*
 * Independent-tempo SFX overlay.
 *
 * The SFX stream is a compact record stream stored in PROGMEM. It is read
 * directly by the timer (pgm_read_byte); no FX SPI and no second ring are
 * required, so there is no mandatory second queue. It drives one borrowed music
 * channel on its own tick callback (index 1) at its own tempo, exactly the way
 * the original library borrows a channel for a sound effect.
 */

/* Read one byte of the SFX record, offset from the current SFX position. */
static inline uint8_t atm_fx_compact_sfx_read(const uint8_t off)
{
	return pgm_read_byte(atm_fx_compact_state.sfx_ptr +
		atm_fx_compact_state.sfx_pos + off);
}

/* Preflight (apply==0) or apply one SFX pass. Returns the record length, 0 for
 * an END record, or a negative error. The record's bitmap must name exactly the
 * borrowed channel. */
static int16_t atm_fx_compact_sfx_walk(const uint8_t apply, uint16_t *gap_out)
{
	const uint8_t len = atm_fx_compact_sfx_read(0);
	if (len == 0) return 0;
	if (len < 5) return -1;

	uint8_t pos = 1;
	uint16_t gap;
	const uint8_t b0 = atm_fx_compact_sfx_read(pos++);
	if (b0 < 0x80) {
		gap = b0;
	} else if (b0 != 0xFF) {
		gap = (uint16_t)(((uint16_t)(b0 & 0x7F) << 8) |
			atm_fx_compact_sfx_read(pos++));
	} else {
		gap = (uint16_t)(((uint16_t)atm_fx_compact_sfx_read(pos) << 8) |
			atm_fx_compact_sfx_read((uint8_t)(pos + 1)));
		pos = (uint8_t)(pos + 2);
	}
	if (pos >= len) return -1;

	const uint8_t bitmap = atm_fx_compact_sfx_read(pos++);
	const uint8_t ch_index = atm_fx_compact_state.sfx_ch;
	if (bitmap != (uint8_t)(1u << ch_index)) return -1;

	if (pos >= len) return -1;
	const uint8_t glen = atm_fx_compact_sfx_read(pos++);
	if (glen == 0) return -1;
	const uint8_t end = (uint8_t)(pos + glen);
	if (end > len || end < pos) return -1;

	struct atm_channel_state *ch = &atm_fx_compact_state.sfx_channel;
	struct atm_synth_state *track = &atm_fx_compact_state.sfx_track;

	if (apply) {
		process_fx(ch_index, track, ch);
	}

	while (pos < end) {
		const uint8_t id = atm_fx_compact_sfx_read(pos);
		const uint8_t sz = atm_fx_compact_cmd_bytes(id);
		if ((uint8_t)(pos + sz) > end || (uint8_t)(pos + sz) < pos) {
			return -1;
		}
		if (apply) {
			struct atm_cmd_data cmd;
			cmd.id = id;
			cmd.params[0] = sz > 1 ? atm_fx_compact_sfx_read((uint8_t)(pos + 1)) : 0;
			cmd.params[1] = sz > 2 ? atm_fx_compact_sfx_read((uint8_t)(pos + 2)) : 0;
			cmd.params[2] = sz > 3 ? atm_fx_compact_sfx_read((uint8_t)(pos + 3)) : 0;
			apply_cmd(ch_index, &cmd, track, ch);
		}
		pos = (uint8_t)(pos + sz);
	}

	if (pos != len) return -1;
	if (gap_out) *gap_out = gap;
	return (int16_t)len;
}

static void atm_fx_compact_sfx_tick_handler(uint8_t cb_index, void *priv)
{
	(void)cb_index;
	(void)priv;

#if ATM_FX_COMPACT_DIAG
	if (atm_fx_compact_state.sfx_ticks != 0xFFFF) {
		atm_fx_compact_state.sfx_ticks++;
	}
#endif

	if (!atm_fx_compact_state.sfx_active) {
		osc_set_tick_callback(1, NULL, NULL);
		return;
	}

	const uint16_t gap = atm_fx_compact_state.sfx_gap;

	if (gap != 0) {
		atm_fx_compact_state.sfx_gap = (uint16_t)(gap - 1);
		process_fx(atm_fx_compact_state.sfx_ch,
			&atm_fx_compact_state.sfx_track,
			&atm_fx_compact_state.sfx_channel);
		osc_set_tick_rate(1, atm_fx_compact_state.sfx_track.tick_rate);
	} else {
		/* Pass tick. Preflight before mutation; PROGMEM is resident. */
		if (atm_fx_compact_state.sfx_pos >= atm_fx_compact_state.sfx_end) {
			atm_fx_compact_stop_sfx();
			return;
		}
		const int16_t rec_len = atm_fx_compact_sfx_walk(0, NULL);
		if (rec_len <= 0) {
			/* END or malformed: restore the borrowed voice and unregister. */
			atm_fx_compact_stop_sfx();
			return;
		}

		uint16_t next_gap = 0;
		(void)atm_fx_compact_sfx_walk(1, &next_gap);
		atm_fx_compact_state.sfx_pos += (uint16_t)rec_len;
		atm_fx_compact_state.sfx_gap = next_gap;
		osc_set_tick_rate(1, atm_fx_compact_state.sfx_track.tick_rate);

		if (!(atm_fx_compact_state.sfx_track.channel_active_mute & 0xF0)) {
			/* SFX ran its course. */
			atm_fx_compact_stop_sfx();
		}
	}

#if ATM_FX_COMPACT_DIAG
	atm_fx_compact_state.sfx_last_inc =
		osc_params_array[atm_fx_compact_state.sfx_ch].phase_increment;
#endif
}
#endif /* ATM_FX_COMPACT_SFX */

/* ------------------------------------------------------------------------- */

void atm_fx_compact_stop(void)
{
#if defined(__AVR__) && ATM_HAS_OSC_CH3 && ATM_HAS_NOISE
	osc_impact = 0;
#endif
	ATM_FX_COMPACT_ATOMIC {
		atm_fx_compact_state.active = 0;
		atm_fx_compact_state.paused = 0;
		osc_set_tick_callback(0, NULL, NULL);
	}
#if ATM_FX_COMPACT_SFX
	atm_fx_compact_stop_sfx();
#endif
	/* Mute the owned voices. */
	for (uint8_t n = 0; n < OSC_CH_COUNT; n++) {
		osc_params_array[n].vol = 0;
	}
}

uint8_t atm_fx_compact_is_active(void)
{
	return atm_fx_compact_state.active;
}

void atm_fx_compact_pause(void)
{
#if defined(__AVR__) && ATM_HAS_OSC_CH3 && ATM_HAS_NOISE
	osc_impact = 0;
#endif
	if (!atm_fx_compact_state.active || atm_fx_compact_state.paused) {
		return;
	}
	ATM_FX_COMPACT_ATOMIC {
		for (uint8_t n = 0; n < OSC_CH_COUNT; n++) {
			atm_fx_compact_state.paused_vol[n] = osc_params_array[n].vol;
			osc_params_array[n].vol = 0;
		}
		atm_fx_compact_state.paused = 1;
		osc_set_tick_callback(0, NULL, NULL);
	}
}

void atm_fx_compact_resume(void)
{
	if (!atm_fx_compact_state.active || !atm_fx_compact_state.paused) {
		return;
	}
	ATM_FX_COMPACT_ATOMIC {
		for (uint8_t n = 0; n < OSC_CH_COUNT; n++) {
			osc_params_array[n].vol = atm_fx_compact_state.paused_vol[n];
		}
		atm_fx_compact_state.paused = 0;
		osc_set_tick_callback(0, atm_fx_compact_tick_handler, NULL);
	}
}

uint8_t atm_fx_compact_is_paused(void)
{
	return atm_fx_compact_state.paused;
}

void atm_fx_compact_play(uint32_t offset, uint32_t length)
{
	/* Atomic replacement: stop previous playback (mutes owned voices and
	 * restores any borrowed SFX voice) before touching the descriptor. */
	atm_fx_compact_stop();

#if ATM_FX_COMPACT_SFX
	atm_fx_compact_channels_init();
#endif
	atmlib_state.channel_active_mute = 0b11110000;
	atmlib_state.tick_rate = 25;

	/* Byte 0 is the 0xD2 register-stream magic; bytes 1..3 are the
	 * little-endian loop_start_rel (host-validated upper byte 0). Only the
	 * low two bytes are needed for the 16-bit relative representation. */
	uint8_t header[3];
	atm_fx_compact_fetch(offset, header, 3);
	const uint16_t loop_rel = (uint16_t)(
		header[1] | ((uint16_t)header[2] << 8));
	const uint16_t end = (uint16_t)length - 1;
	if (header[0] != 0xD2 || loop_rel < 4 || !length ||
	    loop_rel >= end) {
		atm_fx_compact_state.error = 1;
		return;
	}
	ATM_FX_COMPACT_ATOMIC {
		atm_fx_compact_state.stream_base = offset;
		atm_fx_compact_state.head = 0;
		atm_fx_compact_state.tail = 0;
		atm_fx_compact_state.next_offset = 4;
		atm_fx_compact_state.stream_end = end;
		atm_fx_compact_state.loop_start = loop_rel;
		atm_fx_compact_state.active = 1;
		atm_fx_compact_state.gap = 0;
		atm_fx_compact_state.error = 0;
#if ATM_FX_COMPACT_DIAG
		atm_fx_compact_state.ticks = 0;
		atm_fx_compact_state.underruns = 0;
		atm_fx_compact_state.service_gap = 0;
		atm_fx_compact_state.max_service_gap = 0;
		atm_fx_compact_state.serviced = 0;
		atm_fx_compact_state.stop_tick = 0;
		atm_fx_compact_state.max_record = 0;
		atm_fx_compact_state.window = 0;
		atm_fx_compact_state.max_window = 0;
#endif
	}

	/* Prefill the first record before arming. The callback is still
	 * unregistered, so SPI runs with sample interrupts enabled and the timer
	 * cannot observe a partial ring. */
	atm_fx_compact_fill();

	osc_set_tick_rate(0, 25);
	ATM_FX_COMPACT_ATOMIC {
		osc_set_tick_callback(0, atm_fx_compact_tick_handler, NULL);
	}
}

void atm_fx_compact_service(void)
{
#if ATM_FX_COMPACT_DIAG
	atm_fx_compact_state.serviced++;
	atm_fx_compact_state.service_gap = 0;
	atm_fx_compact_state.window = 0;
#endif

	if (!atm_fx_compact_state.active || atm_fx_compact_state.paused) {
		return;
	}

	atm_fx_compact_fill();
}

#if ATM_FX_COMPACT_SFX
void atm_fx_compact_play_sfx(uint8_t channel_index, const uint8_t *stream, uint32_t length)
{
	/* Replace any current SFX first: restores its borrowed voice. */
	atm_fx_compact_stop_sfx();

	struct atm_channel_state *mch = &channels[channel_index];

	ATM_FX_COMPACT_ATOMIC {
		/* Borrow: save the audible music voice, silence it, and redirect the
		 * music channel's effects into the saved shadow so music keeps
		 * advancing behind the borrowed channel. */
		atm_fx_compact_state.sfx_save = osc_params_array[channel_index];
		memset(&osc_params_array[channel_index], 0, sizeof(osc_params_array[0]));
		mch->dst_osc_params = &atm_fx_compact_state.sfx_save;

		struct atm_channel_state *sch = &atm_fx_compact_state.sfx_channel;
		memset(sch, 0, sizeof(*sch));
#if ATM_HAS_FX_NOTE_RETRIG
		sch->arpCount = 0x80;
#endif
		sch->mod = 0x7F;
		sch->dst_osc_params = &osc_params_array[channel_index];

		atm_fx_compact_state.sfx_track.tick_rate = 25;
		atm_fx_compact_state.sfx_track.channel_active_mute =
			(uint8_t)(1u << (channel_index + OSC_CH_COUNT));

		atm_fx_compact_state.sfx_ptr = stream;
		atm_fx_compact_state.sfx_end = length;
		atm_fx_compact_state.sfx_pos = 1; /* skip magic/version header */
		atm_fx_compact_state.sfx_gap = 0;
		atm_fx_compact_state.sfx_ch = channel_index;
		atm_fx_compact_state.sfx_active = 1;
#if ATM_FX_COMPACT_DIAG
		atm_fx_compact_state.sfx_ticks = 0;
		atm_fx_compact_state.sfx_start_tick = atm_fx_compact_state.ticks;
		atm_fx_compact_state.sfx_stop_tick = 0;
		atm_fx_compact_state.sfx_last_inc = 0;
		atm_fx_compact_state.sfx_restore_inc = 0;
		atm_fx_compact_state.sfx_borrow = channel_index;
		atm_fx_compact_state.sfx_restore_ok = 0;
#endif
	}

	osc_set_tick_rate(1, atm_fx_compact_state.sfx_track.tick_rate);
	ATM_FX_COMPACT_ATOMIC {
		osc_set_tick_callback(1, atm_fx_compact_sfx_tick_handler, NULL);
	}
}

void atm_fx_compact_stop_sfx(void)
{
	if (!atm_fx_compact_state.sfx_active) {
		return;
	}
	const uint8_t ch = atm_fx_compact_state.sfx_ch;

	ATM_FX_COMPACT_ATOMIC {
		osc_set_tick_callback(1, NULL, NULL);
		atm_fx_compact_state.sfx_active = 0;
	}

	/* Restore the music voice from the (possibly music-updated) shadow. */
	osc_params_array[ch] = *channels[ch].dst_osc_params;
	channels[ch].dst_osc_params = &osc_params_array[ch];

#if ATM_FX_COMPACT_DIAG
	atm_fx_compact_state.sfx_stop_tick = atm_fx_compact_state.ticks;
	atm_fx_compact_state.sfx_restore_inc = osc_params_array[ch].phase_increment;
	atm_fx_compact_state.sfx_restore_ok = 1;
#endif
}

uint8_t atm_fx_compact_is_sfx_active(void)
{
	return atm_fx_compact_state.sfx_active;
}
#endif /* ATM_FX_COMPACT_SFX */

#endif /* ATM_FX_COMPACT_IMPL */
