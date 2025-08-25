/*
 * pwm_agg.h
 *
 *  Created on: Aug 25, 2025
 *      Author: msuzer
 */

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <math.h>

typedef struct {
	// outputs (per finished period)
	float i_mean;      // A
	float i_rms;       // A
	float i_pk;        // A (max)
	float i_min;       // A (min)
	float i_pkpk;      // A (pk - min)
	uint32_t samples;  // how many samples accumulated in this period
	uint32_t seq;      // monotonically increasing period index
} pwm_period_t;

typedef struct {
	// config
	float Ts;             // sample period [s], e.g. 1/31250
	float period_s;       // target period [s], e.g. 0.001
	// fractional period in samples
	float period_samps;   // = period_s / Ts  (e.g. 31.25)
	float phase;          // [0, period_samps)
	// accumulators
	float sum;            // sum(i)
	float sumsq;          // sum(i^2)
	float i_max;
	float i_min;
	uint32_t cnt;
	// outputs
	pwm_period_t out;
	bool ready;       // true when a new 'out' is available (latched until read)
} pwm_agg_t;

static inline void pwm_agg_init(pwm_agg_t *a, float Ts, float period_s) {
	a->Ts = Ts;
	a->period_s = period_s;
	a->period_samps = period_s / Ts;
	a->phase = 0.0f;
	a->sum = 0.0f;
	a->sumsq = 0.0f;
	a->i_max = -1e30f;
	a->i_min = +1e30f;
	a->cnt = 0;
	a->out = (pwm_period_t ) { 0 };
	a->ready = false;
}

static inline void pwm_agg_reset_window(pwm_agg_t *a) {
	a->sum = 0.0f;
	a->sumsq = 0.0f;
	a->i_max = -1e30f;
	a->i_min = +1e30f;
	a->cnt = 0;
}

/**
 * Feed one instantaneous current sample (Amps).
 * Returns true when a period just closed and 'a->out' is updated.
 * Cost: a few flops/branch; safe for main-loop, not ISR-critical.
 */
static inline bool pwm_agg_update(pwm_agg_t *a, float i_now) {
	// accumulate this sample
	a->sum += i_now;
	a->sumsq += i_now * i_now;
	if (i_now > a->i_max)
		a->i_max = i_now;
	if (i_now < a->i_min)
		a->i_min = i_now;
	a->cnt++;

	// advance sample-phase by 1 sample
	a->phase += 1.0f;

	// close period when phase wraps past target (fractional-sample approach)
	if (a->phase >= a->period_samps) {
		a->phase -= a->period_samps;

		// finalize outputs
		pwm_period_t o;
		o.samples = a->cnt;
		float invN = (o.samples > 0) ? (1.0f / (float) o.samples) : 0.0f;
		o.i_mean = a->sum * invN;
		o.i_rms = (o.samples > 0) ? (float) sqrtf(a->sumsq * invN) : 0.0f;
		o.i_pk = a->i_max;
		o.i_min = a->i_min;
		o.i_pkpk = o.i_pk - o.i_min;
		o.seq = a->out.seq + 1;

		a->out = o;
		a->ready = true;

		// start new window
		pwm_agg_reset_window(a);
		return true;
	}
	return false;
}

/** Non-blocking read; returns true if a fresh period was consumed. */
static inline bool pwm_agg_take(pwm_agg_t *a, pwm_period_t *dst) {
	if (!a->ready)
		return false;
	*dst = a->out;
	a->ready = false;
	return true;
}

