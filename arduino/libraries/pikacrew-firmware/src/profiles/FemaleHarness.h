#pragma once

constexpr RenderLayout RENDER_LAYOUT = RenderLayout::FemaleHarness;
constexpr uint16_t DEFAULT_ARTNET_UNIVERSE = 1;

// Slot, GPIO, LED count. Keep the original row order, including empty slots.
#define LED_OUTPUTS(X) \
  X(0, 14, (NUM_LEDS_SHOULDER + 2 * NUM_LEDS_BRA_IN)) \
  X(1, 27, (NUM_LEDS_SHOULDER + 2 * NUM_LEDS_BRA_OUT)) \
  X(2, 26, 0) \
  X(3, 25, (NUM_LEDS_SHOULDER + 2 * NUM_LEDS_BRA_OUT)) \
  X(4, 33, (NUM_LEDS_SHOULDER + 2 * NUM_LEDS_BRA_IN)) \
  X(5, 32, 0) \
  X(6, 15, NUM_LEDS_BOTTOM_RIB) \
  X(7,  2, NUM_LEDS_BOTTOM_RIB) \
  X(8,  4, NUM_LEDS_BOTTOM_RIB) \
  X(9, 16, NUM_LEDS_MIDDLE_RIB) \
  X(A, 17, NUM_LEDS_MIDDLE_RIB) \
  X(B,  5, NUM_LEDS_MIDDLE_RIB) \
  X(C, 18, NUM_LEDS_TOP_RIB) \
  X(D, 19, NUM_LEDS_TOP_RIB) \
  X(E, 21, NUM_LEDS_TOP_RIB) \
  X(F, 13, 0) \
  X(G, 12, 0) \
  X(H,  0, 0)