// MainApp.h
#pragma once
#define COMPUTERCARD_NOIMPL
#include "ComputerCard.h"
#include "Clock.h"
#include "UI.h"
#include "Turing.h"
#include "Config.h"

class MainApp : public ComputerCard
{
    Config::Data *settings = nullptr;

public:
    MainApp();
    void ProcessSample() override;

    void PulseLed1(bool status);
    void PulseLed2(bool status);
    bool PulseOutput1(bool status);
    bool PulseOutput2(bool status);
    bool PulseInConnected1();
    bool PulseInConnected2();
    bool tapReceived();
    bool extPulse1Received();
    bool extPulse2Received();

    uint16_t KnobMain();
    uint16_t KnobX();
    uint16_t KnobY();
    bool ModeSwitch();
    bool SwitchDown();
    int16_t readInputIfConnected(Input inputType);

    void divideKnobChanged(uint8_t step);
    void lengthKnobChanged(uint8_t length);

    void updateMainTuring();
    void updateDivTuring();

    uint32_t MemoryCardID();

    void Housekeeping();

    void LoadSettings(bool reset);

    uint64_t processTime;     // TESTING
    uint64_t lastProcessTime; // TESTING
    uint64_t processStepTime; // TESTING

    void blink(uint core, uint32_t interval_ms); // TESTING blinks LED related to core at given freq

    void updateLedState();
    void TEST_write_to_Pulse(int i, bool val);
    void UpdateNotePools();
    void UpdatePulseLengths();
    bool switchChanged();
    void IdleLeds();
    void UpdateCh2Lengths();
    void UpdateCVRange();

    // ---- Grid PO16 "Volts" mode ----
    void SetGridMode(bool enabled) { gridMode = enabled; }
    bool UsbPortIsHost() { return USBPowerState() == DFP; } // Rev 1.1 hardware only
    uint16_t GridLedMask();  // which Grid pots' bits are on right now (core 0)
    uint16_t GridLoopMask(); // which Grid pots are inside the loop (core 0); 0 outside preset 2
    void OnGridButton(uint8_t button, bool pressed); // BU16 button event (core 0)
    void OnGridHello();                               // a Grid module's Setup ran (core 0)
    uint32_t GridButtonLeds();                        // BU16 LED states, 2 bits per button (core 0)
    void LoadSavedPatterns();                         // read saved Grid patterns from flash (core 0, boot)

private:
    Clock clk;
    UI ui;
    Config cfg;

    Turing turingDAC1;
    Turing turingDAC2;
    Turing turingPWM1;
    Turing turingPWM2;
    Turing turingPulseLength1;
    Turing turingPulseLength2;
    uint16_t maxRange = 4095; // maximum pot value

    volatile uint16_t CurrentBPM10 = 1200; // 10x bpm default
    volatile uint16_t newBPM10 = 0;        // 10x bpm default

    uint32_t lastTap = 0;
    uint32_t debounceTimeout = 480; // 10ms in 48khz clock ticks
    uint64_t lastChangeTimeUs;
    volatile bool pendingSave;

    bool pulseLed1_status = 0;
    bool pulseLed2_status = 0;

    enum LedMode
    {
        STATIC_PATTERN,
        DYNAMIC_PWM
    };
    LedMode ledMode = DYNAMIC_PWM;
    uint64_t lengthChangeStart = 0;
    void showLengthPattern(int length);

    bool oldSwitch = 0;

    void sysexRespond();
    void handleSysExMessage(const uint8_t *data, size_t len);

    void SendLiveStatus();
    uint8_t midiHi(uint8_t input);
    uint8_t midiLo(uint8_t input);

    bool sendViz = false;

    // To handle CV mapping
    int16_t cv_lut[256];
    void cv_map_build(int32_t low, int32_t high);
    void cv_set_mode(uint8_t mode);
    int16_t cv_map_u8(uint8_t x);

    // Experimental - CV2 to note offset
    int CVtoMidiOffset(int16_t raw);
    uint8_t midiOffset = 0;

    // Experimental trigger reset from AudioCV 2
    void onRisingEdgeAudio1();
    void detectAudio1RisingEdge();

    // Grid PO16 "Volts" mode
    volatile bool gridMode = false; // set once at boot: USB is in host mode
    bool PotModeActive();           // Grid connected and Z switch in the middle (preset 2)
    bool ChainMode();               // loop length 16: all 16 pots form one sequence
    uint8_t VoltsSum(uint16_t reg, int firstPot, int numPots);
    void WriteChannel1(uint8_t value, int midiNote);
    void WriteChannel2(uint8_t value, int midiNote);

    // Grid BU16 buttons (Labyrinth-style). Button events arrive on core 0; edits to the
    // shift registers are queued and applied on core 1 so they never race the clock.
    enum GridOp : uint8_t
    {
        OP_BIT_ON, // not queued: held keys act through forceBit on clock steps
        OP_BIT_OFF,
        OP_SHIFT_LEFT,
        OP_SHIFT_RIGHT,
        OP_SAVE, // shift + column 1
        OP_RECALL,
        OP_RESET_START,
        OP_CLEAR
    };
    static constexpr unsigned GRID_CMD_QUEUE = 16;
    volatile uint8_t gridCmdQueue[GRID_CMD_QUEUE];
    volatile uint8_t gridCmdHead = 0; // written by core 0
    volatile uint8_t gridCmdTail = 0; // written by core 1
    volatile int8_t forceBit[2] = {-1, -1}; // per row: -1 none, 0/1 while Bit Off/On is held
    bool shiftHeld = false;
    volatile bool muted[2] = {false, false};    // latched by BU16 row 3, buttons 1-2
    volatile bool reversed[2] = {false, false}; // latched by BU16 row 3, buttons 3-4
    bool muteApplied[2] = {false, false};       // core 1: mute already written to the outputs

    void QueueGridOp(uint8_t op, uint8_t row);
    void ServiceGridCommands(); // core 1
    void ApplyGridOp(uint8_t op, uint8_t row);
    int8_t ForceFor(bool chain, int row);

    // Saved patterns: slot 0 = channel 1, slot 1 = channel 2, slot 2 = chained (length 16)
    struct SavedPatterns
    {
        uint32_t magic;
        uint16_t pattern[3];
        uint8_t valid[3];
        uint8_t reserved;
    };
    static constexpr uint32_t PATTERNS_MAGIC = 0x54585031; // "TXP1"
    SavedPatterns saved = {};
    volatile bool patternsDirty = false; // set on core 1 by Save
    bool patternsSavePending = false;
    uint64_t patternsSaveAtUs = 0;
};
