// MainApp.cpp
#include "MainApp.h"
#include <cstdio>
#include "pico/time.h" // temporary for testing
#include <inttypes.h>  // temporary for testing
#include "tusb.h"
#include "GridLink.h"

// Config variables in HEX
const int CARD_NUMBER = 0x03;
const int MAJOR_VERSION = 0x01;
const int MINOR_VERSION = 0x05;
const int POINT_VERSION = 0x00;

MainApp::MainApp()

    // Initialise the Turing machines with variations of the memory card ID, unique but not random
    : turingDAC1(8, MemoryCardID()),
      turingDAC2(8, MemoryCardID() * 2),
      turingPWM1(8, MemoryCardID() * 3),
      turingPWM2(8, MemoryCardID() * 4),
      turingPulseLength1(8, MemoryCardID() * 5),
      turingPulseLength2(8, MemoryCardID() * 6)

{

    ui.init(this, &clk);
}

void MainApp::UpdateNotePools()
{
    // create note pools for PWM precision CV outputs
    bool p = ModeSwitch();
    int base_note = 48; // C3
    int range = settings->preset[p].range;
    int scale = settings->preset[p].scale;
    turingPWM1.UpdateNotePool(base_note, range, scale);
    turingPWM2.UpdateNotePool(base_note, range, scale);
}

void MainApp::UpdatePulseLengths()
{

    bool p = ModeSwitch();
    uint8_t lengthMode = settings->preset[p].length;

    switch (lengthMode)
    {
    case 0:
        ui.SetPulseLength(1);
        ui.SetPulseMod(0);
        break;
    case 1:
        ui.SetPulseLength(25);
        ui.SetPulseMod(0);
        break;
    case 2:
        ui.SetPulseLength(50);
        ui.SetPulseMod(0);
        break;
    case 3:
        ui.SetPulseLength(75);
        ui.SetPulseMod(0);
        break;
    case 4:
        ui.SetPulseLength(99);
        ui.SetPulseMod(0);
        break;
    case 5:
        ui.SetPulseLength(15);
        ui.SetPulseMod(12);
        break;
    case 6:
        ui.SetPulseLength(50);
        ui.SetPulseMod(30);
        break;
    default:
        // Optional: Handle out-of-range values for `setting`
        ui.SetPulseLength(1);
        ui.SetPulseMod(0);
        break;
    }
}

void MainApp::LoadSettings(bool reset)
{
    // Load or initialise config
    cfg.load(reset); // 1 = force reset
    settings = &cfg.get();
    CurrentBPM10 = settings->bpm; // load bpm from settings file NB bpm always 10x i.e 1200 = 120.0 bpm.
    clk.setBPM10(CurrentBPM10);

    UpdateNotePools();
    UpdatePulseLengths();
    UpdateCh2Lengths();
    UpdateCVRange();
}

void __not_in_flash_func(MainApp::ProcessSample)()
{
    if (gridMode)
    {
        ServiceGridCommands();
        // Mute takes effect at once (outputs otherwise only change on clock steps)
        for (int ch = 0; ch < 2; ++ch)
        {
            bool m = muted[ch] && PotModeActive();
            if (m && !muteApplied[ch])
            {
                if (ch == 0) { AudioOut1(0); CVOut1MIDINote(60 + midiOffset); PulseOut1(false); }
                else         { AudioOut2(0); CVOut2MIDINote(60 + midiOffset); PulseOut2(false); }
            }
            muteApplied[ch] = m;
        }
    }

    // TEST_write_to_Pulse(0, true); // pulse to test on oscilloscope

    // Call tap before ui.tick and before clk.tick, so that reset triggered tap is tapped make it to ui.
    if (tapReceived())
    {
        uint32_t now = clk.GetTicks();
        uint16_t tempBPM = clk.TapTempo(now);
        if (tempBPM > 0 && newBPM10 == 0)
        {
            newBPM10 = tempBPM;
        }
    }
    if (extPulse1Received())
    {
        uint32_t now = clk.GetTicks();
        clk.TapTempo(now);
        clk.ExtPulse1();
    }

    if (extPulse2Received())
    {

        clk.ExtPulse2();
    }

    clk.Tick();

    ui.Tick();

    detectAudio1RisingEdge();

    // CVOut1((clk.GetPhase() >> 20) - 2048); // just for debugging, remove
    // CVOut2((clk.TEST_subclock_phase >> 20) - 2048);

    // blink(1, 50); // show that Core 1 is alive

    // TEST_write_to_Pulse(0, false); // oscilloscope test
}

void MainApp::Housekeeping()
{

    static uint8_t packet[128];

    // In Grid mode USB is a host, so there is no device-side MIDI (web editor) to service
    while (!gridMode && tud_midi_available())
    {
        size_t len = tud_midi_stream_read(packet, sizeof(packet));
        handleSysExMessage(packet, len);
    }

    // LedOn(2, pendingSave);
    uint64_t nowUs = time_us_64();

    // BPM changed?

    if (newBPM10 > 0 && newBPM10 < 8000 && newBPM10 != CurrentBPM10)
    {
        settings->bpm = newBPM10;
        CurrentBPM10 = newBPM10;
        newBPM10 = 0;

        lastChangeTimeUs = nowUs;
        pendingSave = true;
    }
    else if (newBPM10 > 0 && (newBPM10 >= 8000 || newBPM10 == CurrentBPM10))
    {
        // Clear invalid or duplicate BPM
        newBPM10 = 0;
    }

    // Saved Grid patterns: write to flash 2 s after the last Save (writing pauses core 1 briefly)
    if (patternsDirty)
    {
        patternsDirty = false;
        patternsSavePending = true;
        patternsSaveAtUs = nowUs + 2000000;
    }
    if (patternsSavePending && nowUs >= patternsSaveAtUs && !pendingSave)
    {
        SavedPatterns copy = saved;
        Config::saveExtra(&copy, sizeof copy);
        patternsSavePending = false;
    }

    // Has 2 seconds passed since last change, and save is pending?
    if (pendingSave && (nowUs - lastChangeTimeUs >= 2000000))
    {
        cfg.save();
        pendingSave = false;
    }

    // blink(0, 250); // show that Core 0 is alive

    ui.SlowUI(); // call knob checking etc

    updateLedState();

    ui.UpdatePulseMod(turingPulseLength1.DAC_8(), turingPulseLength2.DAC_8());

    UpdatePulseLengths();

    // Check if external clocks have been unplugged
    if (clk.getExternalClock1() && !PulseInConnected1())
    {

        clk.setExternalClock1(false);
        CurrentBPM10 = settings->bpm;
        clk.setBPM10(CurrentBPM10);
    }

    if (!PulseInConnected2() && clk.getExternalClock2())
    {
        clk.setExternalClock2(false);
    }

    if (Connected(CV2))
    {
        midiOffset = CVtoMidiOffset(CVIn2());
    }
    else
    {
        midiOffset = 0;
    }

    if (!gridMode && sendViz && tud_midi_n_mounted(0))
    {
        SendLiveStatus();
        sendViz = false;
    }
}

void MainApp::PulseLed1(bool status)
{
    pulseLed1_status = status;
}

void MainApp::PulseLed2(bool status)
{

    pulseLed2_status = status;
}

bool MainApp::PulseOutput1(bool requested)
{
    bool emit = false;
    bool isTuringMode = settings->preset[ModeSwitch()].pulseMode1;

    if (isTuringMode && requested)
    {
        emit = (turingPWM1.DAC_8() & 0x01);
    }
    else
    {
        emit = requested;
    }

    if (muted[0] && PotModeActive())
        emit = false; // muted from the Grid: no pulses (CV outs go to 0 V in WriteChannel1/2)

    PulseOut1(emit);
    sendViz = true;
    return emit;
}

bool MainApp::PulseOutput2(bool requested)
{
    bool emit = false;
    bool isTuringMode = settings->preset[ModeSwitch()].pulseMode2;

    if (isTuringMode && requested)
    {
        emit = (turingPWM2.DAC_8() & 0x01);
    }
    else
    {
        emit = requested;
    }

    if (muted[1] && PotModeActive())
        emit = false;

    PulseOut2(emit);
    sendViz = true; // for testing

    return emit;
}

bool MainApp::PulseInConnected1()
{
    return Connected(Pulse1);
}

bool MainApp::PulseInConnected2()
{
    return Connected(Pulse2);
}

bool(MainApp::tapReceived)()
{
    if (PulseInConnected1())
    {
        return false;
    }
    else
    {
        // clk.setExternalClock1(false); // Remove to check what happens
        return (SwitchChanged() && SwitchVal() == Down);
    }
}

bool MainApp::extPulse1Received()
{
    if (PulseInConnected1() && PulseIn1RisingEdge())
    {
        clk.setExternalClock1(true);
        return true;
    }
    else
    {
        return false;
    }
}

bool MainApp::extPulse2Received()
{
    if (PulseInConnected2() && PulseIn2RisingEdge())
    {

        clk.setExternalClock2(true);
        return true;
    }
    else
    {
        return false;
    }
}

uint16_t MainApp::KnobMain()
{
    return KnobVal(Main);
}
uint16_t MainApp::KnobX()
{
    return KnobVal(X);
}
uint16_t MainApp::KnobY()
{
    return KnobVal(Y);
}

bool MainApp::ModeSwitch()
{ // 1 = up 0 = middle (or down)
    // Start with the physical switch reading
    bool switchUp = (SwitchVal() == Up);

    // Read CV/Audio input
    int16_t cv = AudioIn2();

    // If CV strongly high (> +300) → force switchUp
    if (cv > 300)
    {
        switchUp = true;
    }
    // If CV strongly low (< -300) → force switchDown
    else if (cv < -300)
    {
        switchUp = false;
    }
    // Otherwise: leave switchUp as per physical switch

    return switchUp;
}

bool MainApp::SwitchDown()
{
    return SwitchVal() == Down;
}

bool MainApp::switchChanged()
{
    // 1 = up 0 = middle (or down)
    bool result = false;
    bool newSwitch = ModeSwitch();
    if (newSwitch != oldSwitch)
    {
        result = true;
        oldSwitch = newSwitch;
    }
    return result;
}

void MainApp::divideKnobChanged(uint8_t step)
{
    clk.UpdateDivide(step);
};

void MainApp::lengthKnobChanged(uint8_t length)
{

    bool p = ModeSwitch();

    int lengthPlus = settings->preset[p].looplen - 1; // Because 1-1 = 0, 0-1 = -1

    turingDAC1.updateLength(length);
    turingDAC2.updateLength(length + lengthPlus);
    turingPWM1.updateLength(length);
    turingPWM2.updateLength(length + lengthPlus);
    turingPulseLength1.updateLength(length);
    turingPulseLength2.updateLength(length + lengthPlus);

    // This is where to place the LED animation for length changes
    showLengthPattern(length);
    UpdatePulseLengths();
}

void MainApp::UpdateCh2Lengths()
{
    bool p = ModeSwitch();
    int lengthPlus = settings->preset[p].looplen - 1; // Because 1-1 = 0, 0-1 = -1
    uint16_t length = turingPWM1.returnLength();
    turingDAC2.updateLength(length + lengthPlus);
    turingPWM2.updateLength(length + lengthPlus);
    turingPulseLength2.updateLength(length + lengthPlus);
}

void MainApp::UpdateCVRange()
{
    bool p = ModeSwitch();
    int cvRange = settings->preset[p].cvRange;
    cv_set_mode(cvRange);
}

void MainApp::updateMainTuring()
{

    // Update Turing Machines
    turingDAC1.Update(KnobVal(Main), maxRange);
    turingPWM1.SetReverse(PotModeActive() && reversed[0]);
    turingPWM1.Update(KnobVal(Main), maxRange);
    turingPulseLength1.Update(KnobVal(Main), maxRange);

    if (PotModeActive())
    {
        // Volts expander: each Grid pot is the voltage for one bit of the register.
        // Top 8 pots follow channel 1's bits 0-7; at length 16 all 16 pots follow
        // bits 0-15 and both channels output the same value.
        bool chain = ChainMode();
        int8_t force = ForceFor(chain, 0);
        if (force >= 0)
            turingPWM1.ForceFirstBit(force);

        uint16_t reg = turingPWM1.DAC_16();
        // Only pots inside the loop count (lengths below 8 leave the rest of the section unused)
        int len1 = turingPWM1.returnLength();
        uint8_t volts = chain ? VoltsSum(reg, 0, 16) : VoltsSum(reg, 0, len1 < 8 ? len1 : 8);
        int note = turingPWM1.NoteFromValue(volts) + midiOffset;
        WriteChannel1(volts, note);
        if (chain)
            WriteChannel2(volts, note);
        return;
    }

    // Scaled CV out on CV/Audio 1
    uint16_t dac = cv_map_u8(turingDAC1.DAC_8());
    AudioOut1(dac);

    int midi_note = turingPWM1.MidiNote() + midiOffset;
    CVOut1MIDINote(midi_note);
}

void MainApp::updateDivTuring()
{
    turingDAC2.Update(KnobVal(Main), maxRange);
    turingPWM2.SetReverse(PotModeActive() && reversed[1]);
    turingPWM2.Update(KnobVal(Main), maxRange);
    turingPulseLength2.Update(KnobVal(Main), maxRange);

    if (PotModeActive())
    {
        if (ChainMode())
            return; // channel 1 drives both outputs at length 16

        int8_t force = ForceFor(false, 1);
        if (force >= 0)
            turingPWM2.ForceFirstBit(force);

        // Bottom 8 pots follow channel 2's bits 0-7
        int len2 = turingPWM2.returnLength();
        uint8_t volts = VoltsSum(turingPWM2.DAC_16(), 8, len2 < 8 ? len2 : 8);
        WriteChannel2(volts, turingPWM2.NoteFromValue(volts) + midiOffset);
        return;
    }

    // Scaled CV out on CV/Audio 2
    uint16_t dac = cv_map_u8(turingDAC2.DAC_8());
    AudioOut2(dac);

    int midi_note = turingPWM2.MidiNote() + midiOffset;
    CVOut2MIDINote(midi_note);
}

// ---------------- Grid PO16 "Volts" mode ----------------

bool MainApp::PotModeActive()
{
    return gridMode && GridLink::Connected() && !ModeSwitch(); // Z middle = preset 2
}

bool MainApp::ChainMode()
{
    return turingPWM1.returnLength() >= 16;
}

// Sum the pots whose register bit is set (bit i -> pot firstPot + i).
// One pot fully up on its own gives (almost) full scale; more bits add up and clip,
// like the analog Volts expander's summing output.
uint8_t MainApp::VoltsSum(uint16_t reg, int firstPot, int numPots)
{
    uint32_t sum = 0;
    for (int i = 0; i < numPots; ++i)
    {
        if (reg & (1u << i))
            sum += GridLink::pots[firstPot + i];
    }
    sum *= 2; // 0..127 pot -> 0..254
    return sum > 255 ? 255 : (uint8_t)sum;
}

// Muted from the Grid: CV/Audio sits at 0 V; pitch CV at 0 V plus the CV 2 offset
// (MIDI note 60 is calibrated 0 V)
void MainApp::WriteChannel1(uint8_t value, int midiNote)
{
    AudioOut1(muted[0] ? 0 : cv_map_u8(value));
    CVOut1MIDINote(muted[0] ? 60 + midiOffset : midiNote);
}

void MainApp::WriteChannel2(uint8_t value, int midiNote)
{
    AudioOut2(muted[1] ? 0 : cv_map_u8(value));
    CVOut2MIDINote(muted[1] ? 60 + midiOffset : midiNote);
}

// ---------------- Grid BU16 buttons (Labyrinth-style) ----------------
//   Row 1 -> channel 1, row 2 -> channel 2 (at length 16 both rows edit the chained sequence)
//   Columns:          Bit On | Bit Off | Shift Left   | Shift Right
//   (Bit On/Off are held keys, applied on each clock step; see ForceFor)
//   With Shift (BR):  Save   | Recall  | Reset start  | Clear

void MainApp::OnGridButton(uint8_t button, bool pressed)
{
    if (button == 15) // bottom-right: Shift
    {
        shiftHeld = pressed;
        return;
    }
    if (button >= 8 && button <= 11)
    {
        // Row 3 latches: Mute 1, Mute 2, Reverse 1, Reverse 2
        if (pressed && PotModeActive())
        {
            int ch = button & 1;
            if (button < 10)
                muted[ch] = !muted[ch];
            else
                reversed[ch] = !reversed[ch];
        }
        return;
    }
    if (button > 7)
        return; // the rest of rows 3-4 unused for now (shift + 12/13 change Grid pages)

    uint8_t row = button / 4, col = button % 4;

    if (!pressed)
    {
        if (col < 2)
            forceBit[row] = -1; // Bit On/Off released: stop writing
        return;
    }

    if (!PotModeActive())
        return; // buttons, like the pots, only act on preset 2 (Z middle)

    if (shiftHeld)
    {
        QueueGridOp(OP_SAVE + col, row);
    }
    else if (col < 2)
    {
        // Bit On/Off act only on clock steps: while held, each bit that steps into the
        // first position is written on/off. A tap between two steps does nothing.
        forceBit[row] = (col == 0) ? 1 : 0;
    }
    else
    {
        QueueGridOp(col, row);
    }
}

void MainApp::OnGridHello()
{
    // After a page change the releases may never arrive: drop held-key state
    shiftHeld = false;
    forceBit[0] = forceBit[1] = -1;
}

uint32_t MainApp::GridButtonLeds()
{
    if (!gridMode || ModeSwitch())
        return 0; // like the pots, only shown on preset 2
    constexpr uint32_t RED = 1, ORANGE = 2;
    return (muted[0] ? RED << 16 : 0) | (muted[1] ? RED << 18 : 0) |
           (reversed[0] ? ORANGE << 20 : 0) | (reversed[1] ? ORANGE << 22 : 0);
}

void MainApp::QueueGridOp(uint8_t op, uint8_t row)
{
    uint8_t head = gridCmdHead;
    uint8_t next = (uint8_t)((head + 1) % GRID_CMD_QUEUE);
    if (next == gridCmdTail)
        return; // full: drop
    gridCmdQueue[head] = (uint8_t)((op << 1) | row);
    __dmb();
    gridCmdHead = next;
}

void __not_in_flash_func(MainApp::ServiceGridCommands)()
{
    while (gridCmdTail != gridCmdHead)
    {
        __dmb();
        uint8_t tail = gridCmdTail;
        uint8_t c = gridCmdQueue[tail];
        gridCmdTail = (uint8_t)((tail + 1) % GRID_CMD_QUEUE);
        ApplyGridOp(c >> 1, c & 1);
    }
}

void MainApp::ApplyGridOp(uint8_t op, uint8_t row)
{
    bool chain = ChainMode();
    Turing &t = (row == 0 || chain) ? turingPWM1 : turingPWM2;
    int slot = chain ? 2 : row;

    switch (op)
    {
    case OP_SHIFT_LEFT:
        t.ShiftPattern(false);
        break;
    case OP_SHIFT_RIGHT:
        t.ShiftPattern(true);
        break;
    case OP_SAVE:
        saved.magic = PATTERNS_MAGIC;
        saved.pattern[slot] = t.StartAlignedPattern();
        saved.valid[slot] = 1;
        patternsDirty = true;
        break;
    case OP_RECALL:
        if (saved.valid[slot])
            t.LoadPattern(saved.pattern[slot]);
        break;
    case OP_RESET_START:
        t.ResetStart();
        break;
    case OP_CLEAR:
        t.ClearBits();
        break;
    }
}

// Which held Bit On/Off key (if any) writes into this register on each clock step
int8_t MainApp::ForceFor(bool chain, int row)
{
    if (!chain)
        return forceBit[row];
    int8_t a = forceBit[0], b = forceBit[1];
    return a >= 0 ? a : b;
}

void MainApp::LoadSavedPatterns()
{
    SavedPatterns p;
    Config::loadExtra(&p, sizeof p);
    if (p.magic == PATTERNS_MAGIC)
        saved = p;
    else
        saved = {};
}

uint16_t MainApp::GridLedMask()
{
    if (!gridMode || ModeSwitch()) // pots only act on the middle preset
        return 0;
    uint16_t reg1 = turingPWM1.DAC_16();
    if (ChainMode())
        return reg1;
    return (uint16_t)((reg1 & 0xFF) | ((turingPWM2.DAC_16() & 0xFF) << 8));
}

// Pots inside the loop: the first `length` pots of each section (all 16 when chained)
uint16_t MainApp::GridLoopMask()
{
    if (!gridMode || ModeSwitch())
        return 0;
    if (ChainMode())
        return 0xFFFF;
    auto section = [](int len) { return (uint16_t)(len >= 8 ? 0xFF : (1u << len) - 1); };
    return (uint16_t)(section(turingPWM1.returnLength()) | (section(turingPWM2.returnLength()) << 8));
}

uint32_t MainApp::MemoryCardID()
{
    return static_cast<uint32_t>(UniqueCardID());
}

void MainApp::blink(uint core, uint32_t interval_ms)
{

    // uint pin = get_core_num();
    uint pin = core;
    static absolute_time_t next_toggle_time[32]; // indexed by GPIO
    static bool led_state[32] = {false};         // indexed by GPIO

    if (absolute_time_diff_us(get_absolute_time(), next_toggle_time[pin]) < 0)
    {
        led_state[pin] = !led_state[pin];
        LedOn(pin, led_state[pin]);

        next_toggle_time[pin] = make_timeout_time_ms(interval_ms);
    }
}

void MainApp::showLengthPattern(int length)
{
    struct PatternEntry
    {
        int length;
        uint8_t bitmask;
    };

    const PatternEntry patternTable[] = {
        {2, 0b110000},
        {3, 0b111000},
        {4, 0b111100},
        {5, 0b111110},
        {6, 0b111111},
        {8, 0b001111},
        {12, 0b000011},
        {16, 0b110011}};

    uint8_t mask = 0;

    ledMode = STATIC_PATTERN;
    lengthChangeStart = time_us_64();

    for (const auto &entry : patternTable)
    {
        if (entry.length == length)
        {
            mask = entry.bitmask;
            break;
        }
    }

    for (int i = 0; i < 6; ++i)
    {
        if (mask & (1 << (5 - i)))
        {
            LedOn(i);
        }
        else
        {
            LedOff(i);
        }
    }
}

void MainApp::updateLedState()
{

    if (ledMode == DYNAMIC_PWM)
    {

        LedBrightness(0, turingDAC1.DAC_8() << 4);
        LedBrightness(1, turingDAC2.DAC_8() << 4);
        LedBrightness(2, turingPWM1.DAC_8() << 4);
        LedBrightness(3, turingPWM2.DAC_8() << 4);
        LedOn(4, pulseLed1_status);
        LedOn(5, pulseLed2_status);
    }
    else if (ledMode == STATIC_PATTERN)
    {

        if (time_us_64() - lengthChangeStart > 1500000)
        { // 1.5 seconds in µs
            ledMode = DYNAMIC_PWM;
        }
    }
}

void MainApp::TEST_write_to_Pulse(int i, bool val)
{
    PulseOut(i, val);
}

void MainApp::sysexRespond()
{
    const uint8_t sysExStart = 0xF0;
    const uint8_t sysExEnd = 0xF7;
    const uint8_t manufacturerId = 0x7D;
    const uint8_t CARD_NUMBER = 0x03; // Card 03 = Turing Machine
    const uint8_t messageType = 0x02;

    const uint8_t *raw = reinterpret_cast<const uint8_t *>(settings);
    const size_t rawLen = sizeof(Config::Data);

    const size_t maxLen = 7 + ((rawLen + 6) / 7) * 8 + 1;
    uint8_t msg[maxLen];
    size_t out = 0;

    msg[out++] = sysExStart;
    msg[out++] = manufacturerId;
    msg[out++] = CARD_NUMBER;
    msg[out++] = messageType;
    msg[out++] = MAJOR_VERSION;
    msg[out++] = MINOR_VERSION;
    msg[out++] = POINT_VERSION;

    // Encodes the entire settings Data file from config.h
    // Includes:

    // Encode in 7-byte chunks with MSB prefix
    for (size_t i = 0; i < rawLen; i += 7)
    {
        uint8_t msb = 0;
        uint8_t block[7] = {0};

        for (size_t j = 0; j < 7; ++j)
        {
            size_t index = i + j;
            if (index >= rawLen)
                break;

            uint8_t byte = raw[index];
            if (byte & 0x80)
                msb |= (1 << j);

            block[j] = byte & 0x7F;
        }

        msg[out++] = msb;
        for (size_t j = 0; j < 7 && (i + j) < rawLen; ++j)
            msg[out++] = block[j];
    }

    msg[out++] = sysExEnd;
    tud_midi_stream_write(0, msg, out);
}

void MainApp::handleSysExMessage(const uint8_t *data, size_t len)
{
    if (len < 5 || data[0] != 0xF0 || data[len - 1] != 0xF7)
        return; // not a sysex message

    const uint8_t manufacturerId = data[1];
    const uint8_t deviceId = data[2];
    const uint8_t command = data[3];
    const uint8_t *payload = &data[4];
    const size_t payloadLen = len - 5;

    if (manufacturerId != 0x7D || deviceId != 0x03)
        return;

    switch (command)
    {
    case 0x01:
        sysexRespond();
        break;

    case 0x03:
    {
        uint8_t decoded[sizeof(Config::Data)] = {0};
        size_t in = 0, out = 0;

        while (in < payloadLen && out < sizeof(decoded))
        {
            uint8_t msb = payload[in++];
            for (int j = 0; j < 7 && in < payloadLen && out < sizeof(decoded); ++j)
            {
                uint8_t b = payload[in++];
                if (msb & (1 << j))
                    b |= 0x80;
                decoded[out++] = b;
            }
        }

        if (out == sizeof(Config::Data))
        {

            memcpy(settings, decoded, sizeof(Config::Data));

            // Before saving incoming config, overwrite BPM with corrrect local value

            settings->bpm = CurrentBPM10;

            cfg.save();
            LoadSettings(0);
        }
        break;
    }

    default:
        break;
    }
}

void MainApp::IdleLeds()
{
    static uint8_t tick = 0;

    // Use XOR to shuffle the pattern unpredictably
    uint8_t scrambled = tick ^ (tick << 1);
    uint8_t index = scrambled % 6;

    LedOn(index);
    sleep_us(20000); // ~20ms flash
    LedOff(index);

    tick++;
}

// Returns the high 7-bit MIDI-safe byte (bit 7 of input)
uint8_t MainApp::midiHi(uint8_t input)
{
    return (input >> 7) & 0x01;
}

// Returns the low 7-bit MIDI-safe byte (bits 0–6 of input)
uint8_t MainApp::midiLo(uint8_t input)
{
    return input & 0x7F;
}

void MainApp::SendLiveStatus()
{
    // No need for encoding, all bytes <127

    const uint8_t sysExStart = 0xF0;
    const uint8_t sysExEnd = 0xF7;
    const uint8_t manufacturerId = 0x7D;
    const uint8_t deviceId = 0x03;
    const uint8_t messageType = 0x10;

    uint8_t msg[16]; // CHECK THIS!
    size_t out = 0;

    msg[out++] = sysExStart;
    msg[out++] = manufacturerId;
    msg[out++] = deviceId;
    msg[out++] = messageType;

    msg[out++] = midiHi(turingDAC1.DAC_8());
    msg[out++] = midiLo(turingDAC1.DAC_8());

    msg[out++] = midiHi(turingDAC2.DAC_8());
    msg[out++] = midiLo(turingDAC2.DAC_8());

    msg[out++] = midiHi(turingPWM1.DAC_8());
    msg[out++] = midiLo(turingPWM1.DAC_8());

    msg[out++] = midiHi(turingPWM2.DAC_8());
    msg[out++] = midiLo(turingPWM2.DAC_8());

    msg[out++] = KnobVal(Main) >> 5; // 0-4095 down to 0-127
    msg[out++] = ModeSwitch();
    msg[out++] = turingPWM1.returnLength();

    msg[out++] = sysExEnd;

    tud_midi_stream_write(0, msg, out);
}

void MainApp::cv_map_build(int32_t low, int32_t high)
{
    const int32_t span = high - low;              // can be negative
    const int32_t lo = (low < high) ? low : high; // for safety clamp
    const int32_t hi = (low < high) ? high : low;

    for (int x = 0; x < 256; ++x)
    {
        // Exact linear map on 0..255 without overflow; signed-safe.
        // No rounding term so x=255 lands exactly on 'high'.
        int32_t y = low + (span * x) / 255;

        // Optional safety clamp to the given endpoints (supports low>high too)
        if (y < lo)
            y = lo;
        if (y > hi)
            y = hi;

        cv_lut[x] = (int16_t)y;
    }
}

void MainApp::cv_set_mode(uint8_t mode)
{
    // Matches your 4 ranges
    switch (mode)
    {
    case 0: /* ±6V  */
        cv_map_build(-2048, 2047);
        break;
    case 1: /* ±3V  */
        cv_map_build(-1024, 1024);
        break;
    case 2: /* 0..6V*/
        cv_map_build(0, 2047);
        break;
    case 3: /* 0..3V*/
        cv_map_build(0, 1024);
        break; // 0..+2.5V
    default:
        cv_map_build(-2048, 2047);
        break; // safe default
    }
}

int16_t MainApp::cv_map_u8(uint8_t x)
{
    return cv_lut[x]; // O(1) in the audio loop
}

int16_t MainApp::readInputIfConnected(Input inputType)
{
    if (Connected(inputType))
    {
        switch (inputType)
        {
        case Audio1:
            return AudioIn1();
        case Audio2:
            return AudioIn2();
        case CV1:
            return CVIn1();
        case CV2:
            return CVIn2();
        default:
            return 0;
        }
    }
    return 0;
}

#include <stdint.h>

// Returns semitone offset above C3 (0..12).
// VERY CRUDE AND UNCALIBRATED, TREAT AS EXPERIMENTAL
int MainApp::CVtoMidiOffset(int16_t raw)
{
    if (raw == 0)
        return 0; // disconnected -> offset 0

    // Measured centers for C3..C4
    static constexpr int16_t NOTE_COUNTS[13] = {
        -10, // C3
        34,  // C#3
        58,  // D3
        85,  // D#3
        104, // E3
        127, // F3
        153, // F#3
        175, // G3
        202, // G#3
        227, // A3
        253, // A#3
        278, // B3
        303  // C4
    };

    // Midpoint thresholds *2 between adjacent notes (integer-only compare)
    static constexpr int16_t MID_2X[12] = {
        (-10 + 34),  // C3|C#3
        (34 + 58),   // C#3|D3
        (58 + 85),   // D3|D#3
        (85 + 104),  // D#3|E3
        (104 + 127), // E3|F3
        (127 + 153), // F3|F#3
        (153 + 175), // F#3|G3
        (175 + 202), // G3|G#3
        (202 + 227), // G#3|A3
        (227 + 253), // A3|A#3
        (253 + 278), // A#3|B3
        (278 + 303)  // B3|C4
    };

    int c2 = int(raw) * 2;
    int semi = 0;
    while (semi < 12 && c2 >= MID_2X[semi])
        ++semi;

    // Clamp to 0..12 (handles e.g. -1500 -> 0, +1500 -> 12)
    if (semi < 0)
        semi = 0;
    if (semi > 12)
        semi = 12;
    return semi;
}

void MainApp::onRisingEdgeAudio1()
{
    turingDAC1.reset();
    turingDAC2.reset();
    turingPWM1.reset();
    turingPWM2.reset();
    turingPulseLength1.reset();
    turingPulseLength2.reset();
}

void MainApp::detectAudio1RisingEdge()
{

    static int16_t EDGE_THRESHOLD = 0;   // counts; 0 ≈ zero-crossing
    static int16_t EDGE_HYSTERESIS = 32; // counts; ~1.5% FS (adjust as needed)
    static int REFRACTORY_SAMPS = 48;    // samples @48kHz = 1 ms lockout

    static bool inHigh = false; // Schmitt state
    static int lockout = 0;     // refractory counter

    const int16_t s = AudioIn1(); // −2048..2047 (96kHz avg -> fine to read @48k)

    // Count down lockout if active
    if (lockout > 0)
        --lockout;

    // Schmitt thresholds
    const int16_t thHi = EDGE_THRESHOLD + EDGE_HYSTERESIS;
    const int16_t thLo = EDGE_THRESHOLD - EDGE_HYSTERESIS;

    if (!inHigh)
    {
        // Rising transition: only fire if out of lockout
        if (s >= thHi && lockout == 0)
        {
            inHigh = true;
            onRisingEdgeAudio1();
            lockout = REFRACTORY_SAMPS; // minimal debounce
        }
    }
    else
    {
        // Drop back to low only when safely below lower threshold
        if (s <= thLo)
        {
            inHigh = false;
        }
    }
}
