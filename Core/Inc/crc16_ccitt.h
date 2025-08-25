/*
 * crc16_ccitt.h
 *
 *  Created on: Aug 25, 2025
 *      Author: msuzer
 */

#pragma once
#include <stdint.h>
static inline uint16_t crc16_ccitt_false(uint16_t seed, const uint8_t* data, uint32_t len){
  uint16_t crc = seed; // usually 0xFFFF
  for(uint32_t i=0;i<len;i++){
    crc ^= (uint16_t)data[i] << 8;
    for(int b=0;b<8;b++){
      if (crc & 0x8000) crc = (crc << 1) ^ 0x1021;
      else              crc = (crc << 1);
    }
  }
  return crc;
}

