
// master.ino — STM32F407 CDnC Master — IndicatorBoard Full Battery Test
//
// Exercises every command type in CommandTypes.h in sequence.
// Each command is sent, then the ACK is received and verified.
// Results are reported over Serial.
//
// Wiring (STM32F407VET Black → Arduino Uno):
//   PB3 (CLK)  → PD3 (Pin 3)
//   PB5 (DATA) → PD4 (Pin 4)
//   PB4 (CS)   → PD7 (Pin 7)
//   GND        → GND

#include <SmartDrive.h>

//  Pin definitions
#define PIN_CLK PB3
#define PIN_DATA PB5
#define PIN_CS PB4

//  Transport settings
// Stable values confirmed at your bench. Tighten further once all tests pass.
// Set CDNC_DEBUG_MODE 1 to use slower/safer timings during debugging.
#define CDNC_DEBUG_MODE 1

#if CDNC_DEBUG_MODE
static constexpr uint32_t CLK_HALF_US = 50;
static constexpr uint32_t TURNAROUND_MS = 25;
#else
static constexpr uint32_t CLK_HALF_US = 14;
static constexpr uint32_t TURNAROUND_MS = 7;
#endif

//  Library objects ─
STM32ArduinoCDnCTransport transport(PIN_DATA, PIN_CLK, PIN_CS, CLK_HALF_US, TURNAROUND_MS);
BinaryEncoder encoder;
CommunicationManager comms(&encoder, &transport);
IndicatorBoardController indicator(comms);

//  Test result tracking
static uint8_t testsPassed = 0;
static uint8_t testsFailed = 0;

// Last ACK/NACK received — populated by onCommand callback
static volatile bool responseReceived = false;
static volatile uint16_t responseType = 0;
static volatile uint16_t ackedCmd = 0;
static volatile float tempReading = 0.0f;

//  Logger callback ─
void onLog(LogLevel level, const char *msg)
{
#if CDNC_DEBUG_MODE
    switch (level)
    {
    case LogLevel::ERROR:
        Serial.print("[ERR]  ");
        break;
    case LogLevel::WARNING:
        Serial.print("[WARN] ");
        break;
    case LogLevel::INFO:
        Serial.print("[INFO] ");
        break;
    case LogLevel::DEBUG:
        Serial.print("[DBG]  ");
        break;
    }
    Serial.println(msg);
#endif
}

//  Response callback ─
void onCommand(const Command &cmd, void *ctx)
{
    responseType = cmd.commandType;

    if (cmd.commandType == CommandType::SEND_ACK)
    {
        ackedCmd = static_cast<uint16_t>(cmd.params[0]);
        // For GET_TEMP, the reading is in params[1]
        if (ackedCmd == CommandType::GET_TEMP)
        {
            tempReading = static_cast<float>(cmd.params[1]);
        }
    }
    else if (cmd.commandType == CommandType::SEND_NACK)
    {
        ackedCmd = static_cast<uint16_t>(cmd.params[0]);
    }
    responseReceived = true;
}

//  Helper: send a command and wait for ACK
// Returns true if ACK received for the expected command type.
bool sendAndWait(uint16_t expectedAckFor, const char *testName)
{
    responseReceived = false;

    comms.listen();          // drain RX buffer into state machine
    comms.processCommands(); // fire callback if complete frame decoded

    if (!responseReceived)
    {
        Serial.print("  [FAIL] ");
        Serial.print(testName);
        Serial.println(" — no response");
        testsFailed++;
        return false;
    }

    if (responseType == CommandType::SEND_ACK && ackedCmd == expectedAckFor)
    {
        Serial.print("  [PASS] ");
        Serial.println(testName);
        testsPassed++;
        return true;
    }

    Serial.print("  [FAIL] ");
    Serial.print(testName);
    if (responseType == CommandType::SEND_NACK)
    {
        Serial.println(" — NACK received");
    }
    else
    {
        Serial.print(" — unexpected response 0x");
        Serial.println(responseType, HEX);
    }
    testsFailed++;
    return false;
}

//  Individual test functions

void testOledClear()
{
    indicator.oledClear();
    sendAndWait(CommandType::OLED_CLEAR, "OLED_CLEAR");
    delay(200);
}

void testOledPrintStr()
{
    indicator.oledPrintStr(5, 20, "Hello CDnC!");
    sendAndWait(CommandType::OLED_PRINT_STR, "OLED_PRINT_STR");
    delay(500);
}

void testOledSetFont()
{
    indicator.oledSetFont(1); // medium font
    sendAndWait(CommandType::OLED_SET_FONT, "OLED_SET_FONT (medium)");
    delay(200);

    indicator.oledSetFont(0); // back to small
    sendAndWait(CommandType::OLED_SET_FONT, "OLED_SET_FONT (small)");
    delay(200);
}

void testOledSetCursor()
{
    indicator.oledSetCursor(10, 40);
    sendAndWait(CommandType::OLED_SET_CURSOR, "OLED_SET_CURSOR");
    delay(200);
}

void testOledDrawFrame()
{
    indicator.oledDrawFrame(0, 0, 128);
    sendAndWait(CommandType::OLED_DRAW_FRAME, "OLED_DRAW_FRAME");
    delay(500);
}

void testOledDrawBar()
{
    for (uint8_t pct = 0; pct <= 100; pct += 25)
    {
        indicator.oledDrawBar(14, 27, pct);
        char label[24];
        snprintf(label, sizeof(label), "OLED_DRAW_BAR (%d%%)", pct);
        sendAndWait(CommandType::OLED_DRAW_BAR, label);
        delay(300);
    }
}

void testOledSetBrightness()
{
    indicator.oledSetBrightness(64);
    sendAndWait(CommandType::OLED_SET_BRIGHTNESS, "OLED_SET_BRIGHTNESS (dim)");
    delay(500);
    indicator.oledSetBrightness(255);
    sendAndWait(CommandType::OLED_SET_BRIGHTNESS, "OLED_SET_BRIGHTNESS (full)");
    delay(200);
}

void testOledRefresh()
{
    indicator.oledRefresh();
    sendAndWait(CommandType::OLED_REFRESH, "OLED_REFRESH");
    delay(200);
}

void testLedSetBlock()
{
    struct
    {
        uint16_t color;
        const char *name;
    } colors[] = {
        {0xF800, "Red"},
        {0x07E0, "Green"},
        {0x001F, "Blue"},
        {0xFFFF, "White"},
        {0x0000, "Off"},
    };
    for (auto &c : colors)
    {
        indicator.ledSetBlock(c.color);
        char label[32];
        snprintf(label, sizeof(label), "LED_SET_BLOCK (%s)", c.name);
        sendAndWait(CommandType::LED_SET_BLOCK, label);
        delay(400);
    }
}

void testLedSetSingle()
{
    // Sweep red across all LEDs one at a time
    for (uint16_t i = 0; i < 10; i++)
    {
        indicator.ledSetSingle(i, 0xF800); // red
        char label[32];
        snprintf(label, sizeof(label), "LED_SET_SINGLE (idx %d)", i);
        sendAndWait(CommandType::LED_SET_SINGLE, label);
        delay(150);
    }
    // Clear
    indicator.ledSetBlock(0x0000);
    sendAndWait(CommandType::LED_SET_BLOCK, "LED_SET_BLOCK (clear after sweep)");
    delay(300);
}

void testBeep()
{
    indicator.beep(200);
    sendAndWait(CommandType::BEEP, "BEEP (200ms)");
    delay(500);

    indicator.beep(500);
    sendAndWait(CommandType::BEEP, "BEEP (500ms)");
    delay(800);
}

void testGetTemp()
{
    responseReceived = false;
    indicator.getTemp(0); // Celsius

    comms.listen();
    comms.processCommands();

    if (responseReceived && responseType == CommandType::SEND_ACK &&
        ackedCmd == CommandType::GET_TEMP)
    {
        Serial.print("  [PASS] GET_TEMP (Celsius) = ");
        Serial.print(tempReading);
        Serial.println(" C");
        testsPassed++;
    }
    else
    {
        Serial.println("  [FAIL] GET_TEMP (Celsius)");
        testsFailed++;
    }
    delay(300);

    responseReceived = false;
    indicator.getTemp(1); // Fahrenheit
    comms.listen();
    comms.processCommands();

    if (responseReceived && responseType == CommandType::SEND_ACK &&
        ackedCmd == CommandType::GET_TEMP)
    {
        Serial.print("  [PASS] GET_TEMP (Fahrenheit) = ");
        Serial.print(tempReading);
        Serial.println(" F");
        testsPassed++;
    }
    else
    {
        Serial.println("  [FAIL] GET_TEMP (Fahrenheit)");
        testsFailed++;
    }
    delay(300);
}

void testReset()
{
    // mode 0 = OLED clear
    indicator.reset(0);
    sendAndWait(CommandType::RESET, "RESET (OLED clear, mode 0)");
    delay(300);

    // mode 1 = LEDs off
    indicator.reset(1);
    sendAndWait(CommandType::RESET, "RESET (LEDs off, mode 1)");
    delay(300);

    // mode 2 = both
    indicator.reset(2);
    sendAndWait(CommandType::RESET, "RESET (OLED+LEDs, mode 2)");
    delay(300);

    // Note: mode 3 (MCU reboot) intentionally skipped in battery test
}

//  Sequence display on OLED — verifies multi-command pipeline
void testOledSequence()
{
    Serial.println("  Running OLED sequence test...");
    indicator.oledClear();
    sendAndWait(CommandType::OLED_CLEAR, "  SEQUENCE: clear");
    delay(100);

    indicator.oledSetFont(1);
    sendAndWait(CommandType::OLED_SET_FONT, "  SEQUENCE: font");
    delay(100);

    indicator.oledPrintStr(5, 15, "SmartDrive");
    sendAndWait(CommandType::OLED_PRINT_STR, "  SEQUENCE: title");
    delay(100);

    indicator.oledSetFont(0);
    sendAndWait(CommandType::OLED_SET_FONT, "  SEQUENCE: font small");
    delay(100);

    indicator.oledPrintStr(5, 30, "Battery Test");
    sendAndWait(CommandType::OLED_PRINT_STR, "  SEQUENCE: subtitle");
    delay(100);

    indicator.oledDrawFrame(0, 0, 128);
    sendAndWait(CommandType::OLED_DRAW_FRAME, "  SEQUENCE: border");
    delay(800);
}

void setup()
{
    Serial.begin(115200);
    while (!Serial)
        delay(10);

    Logger::setCallback(onLog);
    transport.begin();
    comms.onCommandReceived(onCommand, nullptr);

    Serial.println(" SmartDrive CDnC — IndicatorBoard Battery Test");
    Serial.print(" CLK half-period: ");
    Serial.print(CLK_HALF_US);
    Serial.println(" us");
    Serial.print(" Turnaround:      ");
    Serial.print(TURNAROUND_MS);
    Serial.println(" ms");
#if CDNC_DEBUG_MODE
    Serial.println(" Mode: DEBUG (slower timings, full logging)");
#else
    Serial.println(" Mode: PRODUCTION (fast timings, no protocol logs)");
#endif
    delay(3000);
}

void loop()
{
    testsPassed = 0;
    testsFailed = 0;

    Serial.println("\n--- OLED Tests ---");
    testOledClear();
    testOledPrintStr();
    testOledSetFont();
    testOledSetCursor();
    testOledDrawFrame();
    testOledDrawBar();
    testOledSetBrightness();
    testOledRefresh();
    testOledSequence();

    Serial.println("\n--- LED Tests ---");
    testLedSetBlock();
    testLedSetSingle();

    Serial.println("\n--- Buzzer Tests ---");
    testBeep();

    Serial.println("\n--- Sensor Tests ---");
    testGetTemp();

    Serial.println("\n--- Reset Tests ---");
    testReset();

    Serial.print(" PASSED: ");
    Serial.println(testsPassed);
    Serial.print(" FAILED: ");
    Serial.println(testsFailed);

    // Pause between full test cycles
    delay(5000);
}
