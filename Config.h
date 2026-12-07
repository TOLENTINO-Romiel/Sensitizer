#pragma once
// Actual hardware only. Direct I2C is the default after the PCB mux bypass.
#define USE_TCA9548A 0
#define TOF_MUX_CHANNEL 0
#define NAU_MUX_CHANNEL 1
const long ZERO_OFFSET = 19714L;
const float CALIBRATION_FACTOR = 686.6369f;
const long MIN_LIQUID_DG = 2000; // 200.0 g minimum; must represent liquid, excluding container
const uint16_t PUMP_MS = 800;
const bool SPILL_WET_HIGH = true;
#define PIN_LED_R 5
#define PIN_LED_G 6
#define PIN_LED_B 7
// Confirmed PCB: R=D5, G=D6, B=D7; common cathode connected to GND.
// D7 is digital-only; steady mode colors do not require PWM.
#define LED_HAS_BLUE 1
#define LED_ACTIVE_HIGH 1
// Leave false unless sensor pull-ups are on the switched supply (avoid backfeeding).
#define CUT_SENSOR_POWER_IN_SLEEP 0
#define DEBUG_DEFAULT 1
const uint32_t PERIODIC_LOG_MS = 180000UL;
