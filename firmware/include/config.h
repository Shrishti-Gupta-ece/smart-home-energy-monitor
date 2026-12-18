#pragma once
#include <Arduino.h>
#if __has_include("secrets.h")
  #include "secrets.h"
#else
  #error "Copy include/secrets.h.example to include/secrets.h and edit it"
#endif

#define FW_VERSION        "1.0.0"
#define NODE_ID           "node1"
#define NUM_CHANNELS      4
// ADC1 pins only (ADC2 is unusable while Wi-Fi is on)
static const uint8_t ADC_PINS[NUM_CHANNELS] = {34, 35, 32, 33};

#define MAINS_HZ          50
#define V_NOMINAL         230.0f     // apparent power estimate only (VA, not W)
#define SAMPLE_PERIOD_US  250        // ~4 kHz
#define MEASURE_CYCLES    40         // 40 cycles @50 Hz = 0.8 s window per channel
#define NOISE_FLOOR_A     0.05f      // below this, report 0 A

// Clamp rating: amps that produce 1 V RMS (e.g. SCT-013-030 -> 30). Check YOUR datasheet.
#define CLAMP_RATED_A     30.0f
#define DEFAULT_CAL_A_PER_MV (CLAMP_RATED_A / 1000.0f)

#define TOPIC_FMT         "home/energy/" NODE_ID "/c%d"   // c1..c4 (no wildcards in names!)
#define TOPIC_STATUS      "home/status/" NODE_ID          // online/offline (LWT)
#define SAVE_ENERGY_MS    (5UL * 60UL * 1000UL)
