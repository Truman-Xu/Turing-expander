// GridLink.h — USB-MIDI host link to an Intech Grid PO16 (runs on core 0)
//
// Protocol (see grid/po16_turing_volts.lua):
//   Grid -> Computer : ch 1,  CC 32+v, value 0-127   (v = pot 0..15, row-major from top-left)
//   Computer -> Grid : ch 16, CC v,    0 = LED off, 127 = red
//   Computer -> Grid : ch 16, CC 127   -> Grid re-sends all pot values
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
    // ledMask: bit v set = pot v's red LED on.
    void Task(uint16_t ledMask);
}
