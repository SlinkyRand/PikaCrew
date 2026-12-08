#define PIKACREW_PROFILE "profiles/QueenBed.h"
constexpr char DEVICE_NAME[] = "queen-bed";

// Replace each 0 with the measured LED count for that strip.
constexpr int NUM_LEDS_STRIP_1 = 76;  // TopA
constexpr int NUM_LEDS_STRIP_2 = 203; // Right side
constexpr int NUM_LEDS_STRIP_3 = 152; // Foot
constexpr int NUM_LEDS_STRIP_4 = 203; // Left side
constexpr int NUM_LEDS_STRIP_5 = 76;  // TopB

#include <PikaCrewFirmware.h>