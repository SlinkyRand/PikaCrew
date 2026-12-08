#pragma once

constexpr RenderLayout RENDER_LAYOUT = RenderLayout::Perimeter;
constexpr uint16_t DEFAULT_ARTNET_UNIVERSE = 3;
constexpr bool PERIMETER_WRAP = true;

/* HOW TO DEFINE YOUR PERIMETER
  Viewed from the front for a TV, or from above for a bed or room

                TopA [1] -----> TopB [5]
                +---------------------+
    LeftB [8] ^ |                     | v RightA [2]
              | |                     | |
    LeftA [4] ^ |                     | v RightB [6]
                +---------------------+
              BottomB [7] <----- BottomA [3]

  Clockwise route:
  TopA -> TopB -> RightA -> RightB ->
  BottomA -> BottomB -> LeftA -> LeftB -> TopA

  A comes before B in the direction of travel.
  Reverse a strip when its physical pixel 0 is at the arrow's end.
*/

// Strip number, GPIO, LED count from QueenBed.ino.
// Block-comment unused rows. Replace GPIO_TBD when enabling a row.
#define LED_OUTPUTS(X)                         \
  X(STRIP_1, 25, NUM_LEDS_STRIP_1) /* TopA */   \
  X(STRIP_2, 26, NUM_LEDS_STRIP_2) /* RightA */ \
  X(STRIP_3, 27, NUM_LEDS_STRIP_3) /* BottomA */\
  X(STRIP_4, 14, NUM_LEDS_STRIP_4) /* LeftA */  \
  X(STRIP_5, 33, NUM_LEDS_STRIP_5) /* TopB */   \
  /* X(STRIP_6, GPIO_TBD, NUM_LEDS_STRIP_6) */  \
  /* X(STRIP_7, GPIO_TBD, NUM_LEDS_STRIP_7) */  \
  /* X(STRIP_8, GPIO_TBD, NUM_LEDS_STRIP_8) */  \
  /* End of outputs */

// Clockwise position, strip number, direction.
#define PERIMETER_PATH(X)                      \
  X(TopA,       STRIP_1, FORWARD)              \
  X(TopB,       STRIP_5, REVERSED)             \
  X(RightA,     STRIP_2, FORWARD)              \
  /* X(RightB,  STRIP_6, FORWARD) */           \
  X(BottomA,    STRIP_3, FORWARD)              \
  /* X(BottomB, STRIP_7, FORWARD) */           \
  X(LeftA,      STRIP_4, FORWARD)              \
  /* X(LeftB,   STRIP_8, FORWARD) */           \
  /* End of route */

// Side position, physical output, direction.
// Use REVERSED if LED 0 is at the arrow's end.
#define PERIMETER_PATH(X)                       \
  X(TopA,       STRIP_1, FORWARD)               \
  X(TopB,       STRIP_5, REVERSED)              \
  X(RightA,     STRIP_2, FORWARD)               \
  /* X(RightB,  STRIP_6, FORWARD) */            \
  X(BottomA,    STRIP_3, FORWARD)               \
  /* X(BottomB, STRIP_7, FORWARD) */            \
  X(LeftA,      STRIP_4, FORWARD)               \
  /* X(LeftB,   STRIP_8, FORWARD) */            \
  /* End of route */