/*
 * sample_rb.h
 *
 *  Created on: Aug 25, 2025
 *      Author: msuzer
 */

#pragma once
#include <stdint.h>
#include <stdbool.h>

#ifndef RB_LOG2
#define RB_LOG2 10               // 2^10 = 1024 entries
#endif
#define RB_SIZE (1u << RB_LOG2)
#define RB_MASK (RB_SIZE - 1u)

typedef struct {
  uint16_t status;
  int32_t  ch0_code24;           // sign-extended to 32b
  int32_t  ch1_code24;
  uint16_t crc_rx;               // as read from ADC frame
  uint16_t crc_calc;             // our computed CRC
} ads_sample_t;

typedef struct {
  volatile uint16_t head;        // producer (ISR)
  volatile uint16_t tail;        // consumer (main)
  volatile uint32_t drops;       // overflow counter
  ads_sample_t buf[RB_SIZE];
} sample_rb_t;

static inline void rb_init(sample_rb_t* r){ r->head = r->tail = 0; r->drops = 0; }

static inline bool rb_push_isr(sample_rb_t* r, const ads_sample_t* s) {
  uint16_t h = r->head;
  uint16_t n = (h + 1u) & RB_MASK;
  if (n == r->tail) { r->drops++; return false; }  // full
  r->buf[h] = *s;   // single-writer, safe
  r->head = n;
  return true;
}

static inline bool rb_pop(sample_rb_t* r, ads_sample_t* out) {
  uint16_t t = r->tail;
  if (t == r->head) return false; // empty
  *out = r->buf[t];
  r->tail = (t + 1u) & RB_MASK;
  return true;
}

static inline uint16_t rb_count(const sample_rb_t* r) {
  return (uint16_t)((r->head - r->tail) & RB_MASK);
}

