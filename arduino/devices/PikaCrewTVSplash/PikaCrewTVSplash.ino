#define PIKACREW_PROFILE "profiles/TVSplash.h"

constexpr char DEVICE_NAME[] = "TVSplash";

// Replace each 0 with the measured LED count for that strip.
constexpr int NUM_LEDS_STRIP_1 = 175;  // TopA
constexpr int NUM_LEDS_STRIP_2 = 92;   // RightA
constexpr int NUM_LEDS_STRIP_3 = 175;  // BottomA
constexpr int NUM_LEDS_STRIP_4 = 92;   // LeftA

#include <PikaCrewFirmware.h>