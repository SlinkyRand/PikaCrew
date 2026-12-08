#pragma once

constexpr RenderLayout RENDER_LAYOUT = RenderLayout::MaleHarness;
constexpr uint16_t DEFAULT_ARTNET_UNIVERSE = 0;

// Slot, GPIO, LED count. A count of 0 disables the output.
#define LED_OUTPUTS(X) \
  X(0, 14, NUM_LEDS_STRAP) \
  X(1, 27, NUM_LEDS_TOP) \
  X(2, 26, NUM_LEDS_TOP) \
  X(3, 25, NUM_LEDS_TOP) \
  X(4, 33, 0) \
  X(5, 32, 0) \
  X(6, 15, 0) \
  X(7,  2, 0) \
  X(8,  4, 0) \
  X(9, 16, 0) \
  X(A, 17, 0) \
  X(B,  5, 0) \
  X(C, 18, NUM_LEDS_BOTTOM) \
  X(D, 19, NUM_LEDS_BOTTOM) \
  X(E, 21, NUM_LEDS_BOTTOM) \
  X(F, 13, NUM_LEDS_STRAP) \
  X(G, 12, NUM_LEDS_STRAP) \
  X(H,  0, 0)