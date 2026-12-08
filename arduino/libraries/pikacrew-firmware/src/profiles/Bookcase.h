#pragma once

constexpr RenderLayout RENDER_LAYOUT = RenderLayout::StackedLinear;
constexpr uint16_t DEFAULT_ARTNET_UNIVERSE = 2;

// Slot, GPIO, count. Rows are ordered top to bottom.
#define LED_OUTPUTS(X) \
  X(0, 14, NUM_LEDS_ROW_1) \
  X(1, 27, NUM_LEDS_ROW_2) \
  X(2, 26, NUM_LEDS_ROW_3) \
  X(3, 25, NUM_LEDS_ROW_4) \
  X(4, 33, NUM_LEDS_ROW_5)