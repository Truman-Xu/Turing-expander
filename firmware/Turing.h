#pragma once
#include <stdint.h>

class Turing

{

#define bitRotateL(value, len) ((((value) >> ((len) - 1)) & 0x01) | ((value) << 1))
#define bitRotateLflip(value, len) (((~((value) >> ((len) - 1)) & 0x01) | ((value) << 1)))

public:
    Turing(int length, uint32_t seed);
    void Update(int pot, int maxRange);
    void updateLength(int newLen);
    uint16_t returnLength();
    uint16_t DAC_16();
    uint8_t DAC_8();
    void DAC_print8();
    void DAC_print16();
    void randomSeed(uint32_t seed);
    // uint8_t MidiNote(int low_note, int high_note, int scale_type, int sieve_type);
    void UpdateNotePool(int root_note, int octave_range, int scale_type);
    uint8_t MidiNote();
    uint8_t NoteFromValue(uint8_t val); // map any 0-255 value onto this note pool
    void reset(); // Experimental - resets turing to the value at start of the current cycle

    // ---- Manual editing (Grid buttons, Labyrinth-style). Call on the audio core only. ----
    // Bit 0 is the "first position": the bit that has just rolled in, shown on the top-left pot.
    void ForceFirstBit(bool on);      // set bit 0 (called on a clock step while Bit On/Off is held)
    void ShiftPattern(bool right);    // rotate the loop by one bit; right = towards higher bits
    void ClearBits();                 // all bits off
    void ResetStart();                // rotate back to the start position; keeps bit states
    uint16_t StartAlignedPattern();   // the loop as it was at the start position
    void LoadPattern(uint16_t p);     // load a pattern and make now the start position
    void SetReverse(bool r) { _reverse = r; } // step the loop the other way (towards bit 0)

private:
    uint16_t _sequence = 0; // randomise on initialisation
    int _length = 16;
    inline static uint32_t _seed = 1;
    uint32_t next();
    uint32_t random(uint32_t max);

    static constexpr uint8_t MAX_NOTES = 128;
    uint8_t note_pool[MAX_NOTES];
    int note_pool_size = 0;

    // Experimental: Reset system
    uint16_t _startValue = 0;
    uint8_t _count = 0;

    // Manual editing
    uint8_t _phase = 0; // net forward clock steps since the start position (mod length)
    volatile bool _reverse = false;
    uint16_t LoopMask() const;
    uint16_t RotateLoop(uint16_t v, bool right) const;
    uint16_t Tile(uint16_t v) const; // repeat the low _length bits through all 16 bits
};
