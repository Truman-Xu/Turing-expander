// GridLink.h — USB-MIDI host link to an Intech Grid PO16 (runs on core 0)
//
// Protocol (see grid/po16_turing_volts.lua):
//   Grid -> Computer : ch 1,  CC 32+v, value 0-127   (v = pot 0..15, row-major from top-left)
//   Computer -> Grid : ch 16, CC v,    0 = outside loop (dark), 1 = in loop (dim white), 127 = active (red)
//   Computer -> Grid : ch 16, CC 127   -> Grid re-sends all pot values
//   Computer -> BU16 : ch 16, CC 64+b, 0 = off, 1 = red, 2 = orange   (buttons 8-11)
//   Grid -> Computer : ch 16, CC 125   -> a module's Setup ran (boot or page change)
//   BU16 -> Computer : ch 1, Note 32+b, velocity >0 = press, 0 / Note Off = release
//                      (b = button 0..15, row-major from top-left; BU16 default mapping)
#pragma once
#include <cstdint>

namespace GridLink
{
    constexpr int NUM_POTS = 16;

    // Latest pot values, 0..127, written on core 0, read on core 1
    extern volatile uint8_t pots[NUM_POTS];

    bool Connected();

    // Button events from a BU16, oldest first. Returns false when there are none.
    bool PopButton(uint8_t &button, bool &pressed);

    // Call every ~1 ms from the core 0 loop, after tuh_task().
    // loopMask: bit v set = pot v is inside the loop (lit dim white by the Grid).
    // activeMask: bit v set = pot v's bit is on (lit red). Pots outside loopMask are dark.
    // buttonLeds: 2 bits per button b (bits 2b..2b+1): 0 off, 1 red, 2 orange. Only buttons 8-11 are sent.
    void Task(uint16_t activeMask, uint16_t loopMask, uint32_t buttonLeds);

    // True once after a Grid module's Setup ran (boot or page change). LEDs are re-sent and
    // pot values re-requested automatically; the caller should drop any held-button state.
    bool TakeHello();
}
