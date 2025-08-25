# Rogowski Coil Kilo-Amp Meter (STM32F103 + ADS131M02)

This project is a **kilo-ampere meter** for monitoring welding currents (~1 kHz PWM) using a **Rogowski coil sensor** and a high-performance **ADS131M02 delta-sigma ADC** frontend. The system integrates the Rogowski coil voltage digitally in firmware, enabling precise current measurement with per-unit calibration and temperature compensation.

---

## ✨ Features

- **Sensing**
  - Dual Rogowski coil inputs
  - Bipolar measurement via ADS131M02 (ΔΣ, 24-bit, simultaneous sampling)

- **Analog Frontend**
  - π-input filter per channel:
    - Two series resistors (220 Ω each leg, Option B)
    - 562 Ω burden resistor across inputs
    - 47 nF shunt capacitor (~6 kHz cutoff)
    - Low-capacitance TVS diode for surge suppression
  - Relay matrix for switching between:
    - Coil input
    - GND (offset calibration)
    - Precision reference (LM4050) for gain calibration

- **MCU & Interfaces**
  - STM32F103 (48-pin TQFP, 72 MHz)
  - ADS131M02 connected over SPI1 with DMA
  - UART1 (CH340C) for USB debug (`printf` redirected)
  - I²C OLED display
  - DS18B20 temperature sensor for compensation
  - User LED + button

- **Firmware**
  - Non-blocking design (ring buffer + DMA)
  - **Leaky trapezoidal digital integrator** for Rogowski coil (recovers DC + ripple)
  - **1 ms period aggregator**:
    - Mean (DC component)
    - RMS
    - Peak
    - Peak-to-peak (ripple)
  - CRC16 checking of ADS131M02 frames
  - Non-blocking delays & global tick using TIM2 (1 µs resolution)
  - Debug heartbeat over UART (once per second statistics)

---

## 📐 Hardware Summary

| Component | Purpose |
|-----------|---------|
| ADS131M02 | 2-ch ΔΣ ADC (24-bit) |
| Rogowski Coil | Current sensing (150 mV/kA @ 1 kΩ burden) |
| LM4050 | Precision voltage reference for calibration |
| ULN2003 + Relays | Switching coils / ref / GND |
| CH340C | USB-UART bridge |
| DS18B20 | Temperature measurement |
| STM32F103 | Main MCU, integration, UI, comms |

**Option B filter values (default build):**
- R+ = 220 Ω, R− = 220 Ω  
- Burden resistor Rb = 562 Ω  
- Cshunt = 47 nF  
- fc ≈ 6 kHz  

---

## 🖥️ Firmware Layout

```text
Core/Src/
 ├── main.c            → CubeMX main loop + app init
 ├── ads131m02.c       → ADS131M02 driver (SPI DMA, register access, CRC)
 ├── sample_rb.c/h     → Lock-free single-producer ring buffer
 ├── pwm_agg.c/h       → 1 ms period aggregator
 ├── timebase.c/h      → TIM2 free-running microsecond timebase
 ├── crc16_ccitt.c/h   → CRC-16 CCITT-FALSE checker
 └── ...
```

---

## ⚙️ Bring-up Steps

1. **Hardware connections**
   - PA8 → ADS131M02 CLKIN (8 MHz MCO)
   - PB3/PB4/PB5 → SPI1 SCK/MISO/MOSI
   - PB1 (CS), PB2 (RESET), PB0 (DRDY)
   - UART1 (PA9/PA10) to CH340C

2. **Build with CubeMX**
   - SYSCLK = 72 MHz
   - SPI1 Mode1, DMA TX/RX
   - UART1 @ 115200
   - TIM2 prescaler 71 → 1 µs tick
   - EXTI0 on PB0 (DRDY falling)

3. **Firmware init flow**
   - Reset ADS131M02
   - Configure MODE (32-bit words)
   - Configure CLOCK (HR mode, OSR=128 → 31.25 kS/s)
   - Enable DMA streaming (NULL frames)
   - Start timebase
   - Begin processing samples

4. **Runtime behavior**
   - ISR (EXTI0) → starts SPI DMA
   - DMA complete → parse frame, CRC check, push to ring buffer
   - Main loop:
     - Drain ring buffer
     - Convert samples → volts → amps
     - Run integrator + aggregator
     - Print stats once/second via UART
     - Drive OLED / LED UI

---

## 📊 Debug Output Example

UART1 prints once per second:

ODR ~ 31250 Hz | CRC bad +0 | RB drops +0 | win: N=31 Imean=1200.5A Irms=1210.3A Pk=1250.0A PkPk=80.0A


---

## 🚧 Roadmap

- [ ] Add per-device calibration routine (relay sequencing, known current injection)
- [ ] Store calibration constants & temp coefficients in Flash
- [ ] OLED UI with DC current, ripple, temp
- [ ] Add UART command shell (start cal, dump stats)
- [ ] Optional FreeRTOS port

---

## 🛠️ Development Notes

- **Non-blocking delays**: use `time_us()` from TIM2 free-running counter  
- **Calibration**: relays allow full end-to-end calibration (analog path included)  
- **Integrator**: leaky trapezoid avoids wind-up, DC corner ~0.3 Hz  
- **Buffering**: ring buffer depth = 1024 frames (~32 ms at 31.25 kS/s)  

---

## 📜 License

MIT License. See [LICENSE](LICENSE) for details.
