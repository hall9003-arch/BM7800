/*
 * audio_sync.h - Phase-continuous Dynamic Rate Control (DRC) audio resampler.
 *
 * Keeps bare-metal HDMI/PWM audio tightly synchronized with VSync-locked or
 * timer-paced video on Raspberry Pi 4 (384-frame DMA chunks) and Raspberry Pi 5
 * (1536-frame DMA chunks), with zero frame-boundary clicks and strict latency
 * bounds.
 */

#ifndef BM7800_AUDIO_SYNC_H_
#define BM7800_AUDIO_SYNC_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct audio_sync_state {
	double resample_phase;   /* Fractional source index in [-1.0, 0.0) across frames */
	int16_t prev_l;
	int16_t prev_r;
	int has_prev;

	double ema_queued;       /* Smoothed hardware queue occupancy (48 kHz frames) */
	int ema_init;

	unsigned target_queued;  /* Desired pre-write queue level (48 kHz frames) */
	unsigned max_queued;     /* Hard ceiling above which we drop to prevent lag */
	unsigned chunk_frames;   /* Hardware DMA chunk size (384 Pi 4, 1536 Pi 5) */
};

static inline void audio_sync_reset(struct audio_sync_state *st)
{
	st->resample_phase = 0.0;
	st->prev_l = 0;
	st->prev_r = 0;
	st->has_prev = 0;
	st->ema_queued = (double)st->target_queued;
	st->ema_init = 0;
}

static inline void audio_sync_configure(struct audio_sync_state *st,
                                        unsigned hw_rate,
                                        unsigned chunk_frames,
                                        unsigned buffer_ms)
{
	unsigned cfg_frames;
	unsigned base_target;

	if (chunk_frames == 0)
		chunk_frames = 384;
	st->chunk_frames = chunk_frames;

	/* Target pre-write occupancy:
	 * - Pi 4 (chunk=384, 8 ms):  768 frames (16 ms pre-write, ~24 ms avg)
	 * - Pi 5 (chunk=1536, 32 ms): 1536 frames (32 ms mean pre-write -> dips to
	 *   ~768 right after a 1536-frame DMA pull and peaks at ~2300 right before;
	 *   zero underruns and ~32 ms avg latency). */
	base_target = (chunk_frames >= 1024) ? chunk_frames : (chunk_frames * 2);
	cfg_frames = (hw_rate > 0) ? (hw_rate * buffer_ms / 1000) : base_target;
	if (cfg_frames > base_target + 384)
		st->target_queued = cfg_frames - 384;
	else
		st->target_queued = base_target;

	/* Hard lag ceiling: never let queued audio drift more than ~1.5 frames +
	 * 1 DMA chunk above target (avoids filling Circle's 200 ms ring buffer). */
	st->max_queued = st->target_queued + chunk_frames + 1200;

	audio_sync_reset(st);
}

/*
 * Resamples SRC_FRAMES of interleaved stereo 16-bit PCM into DST_STEREO
 * (up to MAX_OUT_FRAMES) at BASE_RATIO (output frames / source frames),
 * steered smoothly (+/- 1.5%) by the EMA-filtered hardware queue level.
 *
 * Returns the number of output stereo frames written to DST_STEREO (0 if the
 * hardware queue is above MAX_QUEUED and should drain to eliminate lag).
 */
static inline unsigned audio_sync_resample(struct audio_sync_state *st,
                                           const int16_t *src_stereo,
                                           unsigned src_frames,
                                           int16_t *dst_stereo,
                                           unsigned max_out_frames,
                                           double base_ratio,
                                           unsigned queued_frames)
{
	double err, drc, ratio, step, pos, limit;
	unsigned out_count = 0;

	if (!st || !src_stereo || !dst_stereo || src_frames == 0 ||
	    max_out_frames == 0 || base_ratio <= 0.1 || base_ratio > 8.0)
		return 0;

	/* Smooth hardware queue occupancy over ~20 frames (~0.33 s) so Pi 5's
	 * 32 ms DMA sawtooth averages out cleanly without warping pitch. */
	if (!st->ema_init) {
		st->ema_queued = (double)queued_frames;
		st->ema_init = 1;
	} else {
		st->ema_queued = st->ema_queued * 0.95 + (double)queued_frames * 0.05;
	}

	/* Hard ceiling guard: if the queue ever got way ahead (e.g. mode switch or
	 * pause burst), let DMA drain immediately rather than accumulating lag. */
	if (queued_frames > st->max_queued) {
		st->prev_l = src_stereo[(src_frames - 1) * 2 + 0];
		st->prev_r = src_stereo[(src_frames - 1) * 2 + 1];
		st->has_prev = 1;
		st->resample_phase = 0.0;
		return 0;
	}

	/* Dynamic Rate Control: smooth proportional steering (+/- 1.5% max). */
	err = (double)st->target_queued - st->ema_queued;
	drc = err * 0.000025;
	if (drc > 0.015) drc = 0.015;
	if (drc < -0.015) drc = -0.015;

	/* If queue is critically empty (< 1/4 chunk), nudge a bit faster to recover. */
	if (queued_frames < st->chunk_frames / 4 && drc < 0.025)
		drc = 0.025;

	ratio = base_ratio * (1.0 + drc);
	step = 1.0 / ratio;

	if (!st->has_prev) {
		st->prev_l = src_stereo[0];
		st->prev_r = src_stereo[1];
		st->has_prev = 1;
		st->resample_phase = 0.0;
	}

	/* Continuous linear interpolation across frame boundaries.
	 * Sample (src_frames - 1) is at t = src_frames - 1; next frame's sample 0
	 * will be at t = src_frames, bridged via prev_l/prev_r when pos < 0.0. */
	pos = st->resample_phase;
	limit = (double)src_frames - 1.0;

	while (pos < limit && out_count < max_out_frames) {
		int32_t l0, r0, l1, r1;
		double frac;

		if (pos < 0.0) {
			l0 = st->prev_l;
			r0 = st->prev_r;
			l1 = src_stereo[0];
			r1 = src_stereo[1];
			frac = pos + 1.0;
		} else {
			unsigned idx = (unsigned)pos;
			frac = pos - (double)idx;
			l0 = src_stereo[idx * 2 + 0];
			r0 = src_stereo[idx * 2 + 1];
			if (idx + 1 < src_frames) {
				l1 = src_stereo[(idx + 1) * 2 + 0];
				r1 = src_stereo[(idx + 1) * 2 + 1];
			} else {
				l1 = l0;
				r1 = r0;
			}
		}

		dst_stereo[out_count * 2 + 0] = (int16_t)(l0 + (int32_t)((l1 - l0) * frac));
		dst_stereo[out_count * 2 + 1] = (int16_t)(r0 + (int32_t)((r1 - r0) * frac));
		out_count++;
		pos += step;
	}

	/* Save phase relative to next frame's index 0. */
	st->resample_phase = pos - (double)src_frames;
	if (st->resample_phase < -1.0)
		st->resample_phase = -1.0;
	if (st->resample_phase > 4.0)
		st->resample_phase = 0.0;

	st->prev_l = src_stereo[(src_frames - 1) * 2 + 0];
	st->prev_r = src_stereo[(src_frames - 1) * 2 + 1];
	return out_count;
}

#ifdef __cplusplus
}
#endif

#endif /* BM7800_AUDIO_SYNC_H_ */
