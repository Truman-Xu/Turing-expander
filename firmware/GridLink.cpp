// GridLink.cpp
#include "GridLink.h"
#include "tusb.h"
#include "pico/time.h"

namespace GridLink
{
    volatile uint8_t pots[NUM_POTS] = {0};

    namespace
    {
        constexpr uint8_t POT_CHANNEL = 0;  // MIDI ch 1
        constexpr uint8_t POT_CC_BASE = 32;
        constexpr uint8_t LED_CHANNEL = 15; // MIDI ch 16
        constexpr uint8_t DUMP_CC = 127;
        constexpr uint8_t BUTTON_CHANNEL = 0; // MIDI ch 1
        constexpr uint8_t BUTTON_NOTE_BASE = 32;

        // Button event queue (core 0 only)
        constexpr unsigned BUTTON_QUEUE = 32;
        uint8_t buttonQueue[BUTTON_QUEUE];
        unsigned buttonHead = 0, buttonTail = 0;

        void PushButton(uint8_t b, bool pressed)
        {
            unsigned next = (buttonHead + 1) % BUTTON_QUEUE;
            if (next == buttonTail)
                return; // full: drop
            buttonQueue[buttonHead] = (uint8_t)(b | (pressed ? 0x80 : 0));
            buttonHead = next;
        }

        // Ask for pot values a few times after mount; the Grid's Lua may still be starting
        constexpr uint32_t dumpTimesMs[] = {300, 1000, 2500};
        constexpr uint32_t LED_REFRESH_MS = 2000;
        constexpr uint32_t LED_MIN_INTERVAL_MS = 8; // don't flood the Grid's MIDI input

        volatile bool mounted = false;
        uint8_t midiIdx = 0;
        uint32_t mountedAtMs = 0;
        unsigned dumpsSent = 0;
        uint16_t sentMask = 0; // active bits last sent
        uint16_t sentLoop = 0; // in-loop pots last sent
        bool forceLeds = true;
        uint32_t lastFullLedMs = 0;
        uint32_t lastLedSendMs = 0;

        uint32_t NowMs() { return to_ms_since_boot(get_absolute_time()); }

        bool SendCC(uint8_t ch, uint8_t cc, uint8_t val)
        {
            const uint8_t pkt[4] = {0x0B, (uint8_t)(0xB0 | ch), cc, val}; // cable 0, CIN = CC
            return tuh_midi_packet_write(midiIdx, pkt);
        }

        void ReadIncoming()
        {
            uint8_t pkt[4];
            while (tuh_midi_packet_read(midiIdx, pkt))
            {
                uint8_t cin = pkt[0] & 0x0F;
                if ((cin == 0x09 || cin == 0x08) && (pkt[1] & 0x0F) == BUTTON_CHANNEL)
                {
                    // Note On (velocity 0 = release) / Note Off from the BU16
                    int b = pkt[2] - BUTTON_NOTE_BASE;
                    if (b >= 0 && b < 16)
                        PushButton((uint8_t)b, cin == 0x09 && pkt[3] > 0);
                    continue;
                }
                if (cin != 0x0B)
                    continue; // otherwise only CC packets
                if (pkt[1] != (0xB0 | POT_CHANNEL))
                    continue;
                int v = pkt[2] - POT_CC_BASE;
                if (v >= 0 && v < NUM_POTS)
                    pots[v] = pkt[3] & 0x7F;
            }
        }

        // LED state per pot: 0 = outside the loop (dark), 1 = in the loop (dim white), 127 = active (red)
        void SendLeds(uint16_t active, uint16_t loop, uint32_t now)
        {
            if (now - lastLedSendMs < LED_MIN_INTERVAL_MS)
                return;
            active &= loop; // a bit outside the loop is never shown
            bool full = forceLeds || (now - lastFullLedMs >= LED_REFRESH_MS);
            uint16_t changed = full ? 0xFFFF : (uint16_t)((active ^ sentMask) | (loop ^ sentLoop));
            if (!changed)
                return;
            lastLedSendMs = now;
            for (int v = 0; v < NUM_POTS; ++v)
            {
                uint16_t bit = (uint16_t)(1u << v);
                if (changed & bit)
                {
                    uint8_t state = (active & bit) ? 127 : (loop & bit) ? 1 : 0;
                    if (!SendCC(LED_CHANNEL, v, state))
                        return; // TX buffer full: retry the rest next ms
                    sentMask = (uint16_t)((sentMask & ~bit) | (active & bit));
                    sentLoop = (uint16_t)((sentLoop & ~bit) | (loop & bit));
                }
            }
            if (full)
            {
                forceLeds = false;
                lastFullLedMs = now;
            }
        }
    }

    bool Connected() { return mounted; }

    bool PopButton(uint8_t &button, bool &pressed)
    {
        if (buttonTail == buttonHead)
            return false;
        uint8_t v = buttonQueue[buttonTail];
        buttonTail = (buttonTail + 1) % BUTTON_QUEUE;
        button = v & 0x7F;
        pressed = (v & 0x80) != 0;
        return true;
    }

    void Task(uint16_t activeMask, uint16_t loopMask)
    {
        if (!mounted)
            return;
        uint32_t now = NowMs();

        ReadIncoming();

        if (dumpsSent < sizeof(dumpTimesMs) / sizeof(dumpTimesMs[0]) &&
            now - mountedAtMs >= dumpTimesMs[dumpsSent])
        {
            if (SendCC(LED_CHANNEL, DUMP_CC, 127))
                ++dumpsSent;
        }

        SendLeds(activeMask, loopMask, now);
        tuh_midi_write_flush(midiIdx);
    }
}

// ---- TinyUSB MIDI host callbacks ----
extern "C" void tuh_midi_mount_cb(uint8_t idx, const tuh_midi_mount_cb_t *)
{
    using namespace GridLink;
    midiIdx = idx;
    mountedAtMs = NowMs();
    dumpsSent = 0;
    forceLeds = true;
    mounted = true;
}

extern "C" void tuh_midi_umount_cb(uint8_t idx)
{
    if (idx == GridLink::midiIdx)
        GridLink::mounted = false;
}
