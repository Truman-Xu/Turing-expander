// GridLink.h — USB-MIDI host link to an Intech Grid PO16 (runs on core 0)
//
// Protocol (see grid/po16_turing_volts.lua):
//   Grid -> Computer : ch 1,  CC 32+v, value 0-127   (v = pot 0..15, row-major from top-left)
//   Computer -> Grid : ch 16, CC v,    0 = LED off, 127 = red
//   Computer -> Grid : ch 16, CC 127   -> Grid re-sends all pot values
#pragma once
#include <cstdint>

namespace GridLink
{
    constexpr int NUM_POTS = 16;

    // Latest pot values, 0..127, written on core 0, read on core 1
    extern volatile uint8_t pots[NUM_POTS];

    bool Connected();

    // Call every ~1 ms from the core 0 loop, after tuh_task().
    // ledMask: bit v set = pot v's red LED on.
    void Task(uint16_t ledMask);
}
