//
// IndicatorBoard.cpp
//

#include "IndicatorBoard.h"

// ── Font table (will expand as needed)
static const uint8_t *fontMap[] = {
    u8g2_font_ncenB08_tr, // 0: small
    u8g2_font_ncenB10_tr, // 1: medium
};
static constexpr uint8_t FONT_COUNT = sizeof(fontMap) / sizeof(fontMap[0]);

// Constructor
IndicatorBoard::IndicatorBoard(
    U8G2 *u8g2,
    CRGB *ledArray,
    uint8_t numLeds,
    uint8_t dataPin,
    uint8_t clkPin,
    uint8_t csPin,
    uint8_t buzzerPin,
    uint8_t tempPin)
    : _u8g2(u8g2), _leds(ledArray), _numLeds(numLeds), _buzzerPin(buzzerPin), _tempPin(tempPin), _transport(dataPin, clkPin, csPin) // CDnC transport — no Serial dependency
      ,
      _comms(&_encoder, &_transport), _csPin(csPin) // takes addresses of sibling members — safe
{
}

//
// begin() — hardware init, callback registration, splash screen
//
// void IndicatorBoard::begin()
// {
//     // Buzzer
//     pinMode(_buzzerPin, OUTPUT);
//     digitalWrite(_buzzerPin, LOW);

//     // LEDs — caller does FastLED.addLeds<>() before begin(), we just clear
//     fill_solid(_leds, _numLeds, CRGB::Black);
//     FastLED.show();

//     // CDnC transport
//     _transport.begin();

//     // Register the static trampoline — passes 'this' as context so the
//     // static method can call back into our instance methods
//     _comms.onCommandReceived(_commandRouter, this);

//     // OLED splash
//     if (_u8g2)
//     {
//         _u8g2->begin();
//         _u8g2->setFont(u8g2_font_ncenB08_tr);
//         _u8g2->firstPage();
//         do
//         {
//             _u8g2->drawStr(10, 30, "CDnC Ready");
//         } while (_u8g2->nextPage());
//     }
// }

void IndicatorBoard::begin()
{
    // Serial.println("--- [DEBUG] Entering IndicatorBoard::begin ---");
    // Serial.flush();

    // 1. Buzzer Setup
    pinMode(_buzzerPin, OUTPUT);
    digitalWrite(_buzzerPin, LOW);
    // Serial.println("--- [DEBUG] Buzzer Pin Configured ---");
    // Serial.flush();

    // 2. FastLED Initialization
    // If it hangs here, check for 5V power drops or shorts on the LED data line
    // Serial.println("--- [DEBUG] Attempting FastLED.show()... ---");
    // Serial.flush();
    fill_solid(_leds, _numLeds, CRGB::Black);
    FastLED.show(); 
    // Serial.println("--- [DEBUG] FastLED.show() Success ---");
    // Serial.flush();

    // 3. Transport Initialization
    // Serial.println("--- [DEBUG] Starting Transport... ---");
    // Serial.flush();
    _transport.begin();
    // Serial.println("--- [DEBUG] Transport Started ---");
    // Serial.flush();

    // 4. Communication Manager
    // Serial.println("--- [DEBUG] Registering Command Router... ---");
    // Serial.flush();
    _comms.onCommandReceived(_commandRouter, this);
    // Serial.println("--- [DEBUG] Router Registered ---");
    // Serial.flush();

    // 5. OLED / I2C Initialization
    if (_u8g2)
    {
        // Serial.println("--- [DEBUG] Starting OLED u8g2.begin()... ---");
        // Serial.flush();
        
        //This is the most common place for a total system hang
        // _u8g2->begin(); 
        
        // // Serial.println("--- [DEBUG] OLED Hardware Initialized ---");
        // // Serial.flush();
        
        // _u8g2->setFont(u8g2_font_ncenB08_tr);
        // _u8g2->firstPage();
        // do
        // {
        //     _u8g2->drawStr(10, 30, "CDnC Ready");
        // } while (_u8g2->nextPage());
        
        // Serial.println("--- [DEBUG] OLED Splash Drawn ---");
        // Serial.flush();
    }
    else 
    {
    //     Serial.println("--- [DEBUG] OLED Object was NULL, skipping ---");
    //     Serial.flush();
    }

    // Serial.println("--- [DEBUG] Exiting IndicatorBoard::begin ---");
    // Serial.flush();
}

//
// update() — call every loop(), no delay()
//
// Flow for CDnC (half-duplex, master-initiated):
//   1. waitForCS()         — block until master asserts CS (or timeout)
//   2. listen()            — bit-bang in the command frame, validate CRC,
//                            push packed bytes onto the internal CommandQueue
//   3. processCommands()   — unpack queue → fire _handleCommand callback,
//                            which dispatches ACK/NACK back while CS is low
//   4. waitForCSRelease()  — wait for master to deassert CS before next cycle
//
// The buzzer timeout is checked on every call so it fires even while idle.
//
void IndicatorBoard::update()
{
    // Non-blocking buzzer off
    if (_isBuzzing && millis() >= _buzzerEndTime)
    {
        digitalWrite(_buzzerPin, LOW);
        _isBuzzing = false;
    }

    // Flush LEDs only when CS is not asserted (bus is idle)
    if (_ledsDirty && digitalRead(_csPin) == HIGH) {
        FastLED.show();
        _ledsDirty = false;
    }

    // Wait for master — short timeout keeps the loop responsive for the buzzer
    if (!_transport.waitForCS(100))
        return;

    _comms.listen();          // receive frame → push to queue
    _comms.processCommands(); // unpack → _handleCommand → dispatch response
    _transport.waitForCSRelease();
}


// Public hardware API
// These can also be called directly on the Uno for local control.
//

void IndicatorBoard::setFCLEDBlock(Color565 color)
{
    fill_solid(_leds, _numLeds, _unpack565(color));
    _ledsDirty = true; 
    // FastLED.show();
}

void IndicatorBoard::setFCLED(uint16_t index, Color565 color)
{
    if (index < _numLeds)
    {
        _leds[index] = _unpack565(color);
        _ledsDirty = true; 
        // FastLED.show();
    }
}


void IndicatorBoard::setBrightness(uint8_t brightness)
{
    if (_u8g2)
        _u8g2->setContrast(brightness);
}

void IndicatorBoard::clearDisplay()
{
    if (!_u8g2)
        return;
    _u8g2->firstPage();
    do
    { /* intentionally empty */
    } while (_u8g2->nextPage());
}

float IndicatorBoard::readTemp(bool fahrenheit)
{
    int raw = 0;
    for (int i = 0; i < 10; i++)
        raw += analogRead(_tempPin);
    float voltage = (raw / 10.0f) * (5.0f / 1023.0f);
    float c = voltage * 100.0f; // LM35: 10 mV/°C
    return fahrenheit ? (c * 1.8f + 32.0f) : c;
}

//
// Private helpers
//

CRGB IndicatorBoard::_unpack565(Color565 color)
{
    // RGB 5-5-6 layout matching the master-side packing
    uint8_t r = (color >> 11) << 3;
    uint8_t g = ((color >> 6) & 0x1F) << 3;
    uint8_t b = (color & 0x3F) << 2;
    return CRGB(r, g, b);
}

void IndicatorBoard::_sendAck(uint16_t originalCmd, const uint8_t seqNum) {
    _comms.sendResponse(seqNum, originalCmd, ProtocolConstants::ResponseStatus::OK);
}

void IndicatorBoard::_sendNack(uint16_t originalCmd, const uint8_t seqNum, const char* reason) {
    LOG(LogLevel::WARNING, reason);
    _comms.sendResponse(seqNum, originalCmd, ProtocolConstants::ResponseStatus::INVALID_PARAMS);
}

// Static trampoline — recovers the instance and delegates to _handleCommand
void IndicatorBoard::_commandRouter(const Command& cmd, const uint8_t& seqNum, void* context) {
    if (context) {
        static_cast<IndicatorBoard*>(context)->_handleCommand(cmd, seqNum);
    }
}

//
// _handleCommand — the heart of the slave
//
// Rule: always call _sendAck/_sendNack BEFORE doing slow hardware work.
// The master's RX phase opens immediately after turnaround. If we do
// FastLED.show() or u8g2.firstPage() first, the master starts clocking
// while our DATA pin is still busy and we miss the first bits.
//
// Exception: GET_TEMP — the reading itself goes inside the ACK params,
// so we read the sensor first, then dispatch the custom response.
//
void IndicatorBoard::_handleCommand(const Command &cmd, const uint8_t seqNum)
{
    switch (cmd.commandType)
    {

        // ── OLED ─────────────────

    case CommandType::OLED_PRINT_STR:
    {
        if (cmd.params[0].isEmpty() || cmd.params[1].isEmpty() || cmd.params[2].isEmpty())
        {
            _sendNack(cmd.commandType, seqNum, "Missing param");
            break;
        }
        _sendAck(cmd.commandType, seqNum);
        uint16_t x = static_cast<uint16_t>(cmd.params[0]);
        uint16_t y = static_cast<uint16_t>(cmd.params[1]);
        const char *text = static_cast<const char *>(cmd.params[2]);
        if (_u8g2)
        {
            _u8g2->firstPage();
            do
            {
                _u8g2->drawUTF8(x, y, text);
            } while (_u8g2->nextPage());
        }
        break;
    }

    case CommandType::OLED_DRAW_FRAME:
    {
        if (cmd.params[0].isEmpty() || cmd.params[1].isEmpty() || cmd.params[2].isEmpty())
        {
            _sendNack(cmd.commandType, seqNum, "Missing param");
            break;
        }
        _sendAck(cmd.commandType, seqNum);
        uint16_t x = static_cast<uint16_t>(cmd.params[0]);
        uint16_t y = static_cast<uint16_t>(cmd.params[1]);
        uint16_t w = static_cast<uint16_t>(cmd.params[2]);
        if (_u8g2)
        {
            _u8g2->firstPage();
            do
            {
                _u8g2->drawFrame(x, y, w, 10);
            } while (_u8g2->nextPage());
        }
        break;
    }

    case CommandType::OLED_DRAW_BAR:
    {
        if (cmd.params[0].isEmpty() || cmd.params[1].isEmpty() || cmd.params[2].isEmpty())
        {
            _sendNack(cmd.commandType, seqNum, "Missing param");
            break;
        }
        _sendAck(cmd.commandType, seqNum);
        uint16_t x = static_cast<uint16_t>(cmd.params[0]);
        uint16_t y = static_cast<uint16_t>(cmd.params[1]);
        uint8_t percent = static_cast<uint8_t>(cmd.params[2]);
        if (_u8g2)
        {
            _u8g2->firstPage();
            do
            {
                _u8g2->drawFrame(x, y, 100, 10);
                _u8g2->drawBox(x, y, percent, 10);
            } while (_u8g2->nextPage());
        }
        break;
    }

    case CommandType::OLED_CLEAR:
    {
        _sendAck(cmd.commandType, seqNum);
        clearDisplay();
        break;
    }

    case CommandType::OLED_REFRESH:
    {
        _sendAck(cmd.commandType, seqNum);
        // Re-push whatever is in the U8g2 buffer to the display.
        // If you maintain local display state, redraw it here instead.
        if (_u8g2)
        {
            _u8g2->firstPage();
            do
            { /* caller owns content */
            } while (_u8g2->nextPage());
        }
        break;
    }

    case CommandType::OLED_SET_BRIGHTNESS:
    {
        if (cmd.params[0].isEmpty())
        {
            _sendNack(cmd.commandType, seqNum, "Missing param");
            break;
        }
        _sendAck(cmd.commandType, seqNum);
        setBrightness(static_cast<uint8_t>(cmd.params[0]));
        break;
    }

    case CommandType::OLED_SET_FONT:
    {
        if (cmd.params[0].isEmpty())
        {
            _sendNack(cmd.commandType, seqNum, "Missing param");
            break;
        }
        uint8_t fontId = static_cast<uint8_t>(cmd.params[0]);
        if (fontId >= FONT_COUNT)
        {
            _sendNack(cmd.commandType, "Bad font");
            break;
        }
        _sendAck(cmd.commandType, seqNum);
        if (_u8g2)
            _u8g2->setFont(fontMap[fontId]);
        break;
    }

    case CommandType::OLED_SET_CURSOR:
    {
        if (cmd.params[0].isEmpty() || cmd.params[1].isEmpty())
        {
            _sendNack(cmd.commandType, seqNum, "Missing param");
            break;
        }
        _sendAck(cmd.commandType, seqNum);
        if (_u8g2)
        {
            _u8g2->setCursor(
                static_cast<uint16_t>(cmd.params[0]),
                static_cast<uint16_t>(cmd.params[1]));
        }
        break;
    }

        // ── LEDs ──────────────────

    case CommandType::LED_SET_BLOCK:
    {
        if (cmd.params[0].isEmpty())
        {
            _sendNack(cmd.commandType, seqNum, "Missing param");
            break;
        }
        _sendAck(cmd.commandType, seqNum);
        setFCLEDBlock(static_cast<uint16_t>(cmd.params[0]));
        break;
    }

    case CommandType::LED_SET_SINGLE:
    {
        if (cmd.params[0].isEmpty() || cmd.params[1].isEmpty())
        {
            _sendNack(cmd.commandType, seqNum, "Missing param");
            break;
        }
        uint16_t index = static_cast<uint16_t>(cmd.params[0]);
        if (index >= _numLeds)
        {
            _sendNack(cmd.commandType, "Bad index");
            break;
        }
        _sendAck(cmd.commandType, seqNum);
        setFCLED(index, static_cast<uint16_t>(cmd.params[1]));
        break;
    }

        // ── Buzzer ────────────────

    case CommandType::BEEP: {
        if (cmd.params[0].isEmpty()) { _sendNack(cmd.commandType, seqNum, "Missing param"); break; }
        uint16_t dur = static_cast<uint16_t>(cmd.params[0]);
        // Start the clock BEFORE dispatching ACK — dispatch takes ~30-50ms
        digitalWrite(_buzzerPin, HIGH);
        _buzzerEndTime = millis() + dur;
        _isBuzzing = true;
        _sendAck(cmd.commandType, seqNum);   // now this can take as long as it wants
        break;
    }

        // ── Temperature ───────────
        // GET_TEMP is different — the response carries data, not just status.
        // We read the sensor first (fast, ~1ms), then build a custom ACK.

//     case CommandType::GET_TEMP: {
//     bool fahrenheit = !cmd.params[0].isEmpty() &&
//                       (static_cast<uint8_t>(cmd.params[0]) != 0);
//     float temp = readTemp(fahrenheit);
//     // GET_TEMP needs to carry data back — use a VALUE_SOURCE response
//     // or encode temp in a second dispatch. For now, just ACK with status OK
//     // and handle data return separately when you re-enable this test.
//     _sendAck(cmd.commandType, seqNum);
//     break;
// }

        // ── System ────────────────

    case CommandType::RESET:
    {
        if (cmd.params[0].isEmpty())
        {
            _sendNack(cmd.commandType, seqNum, "Missing param");
            break;
        }
        _sendAck(cmd.commandType, seqNum); // ACK before we potentially wipe state
        uint8_t mode = static_cast<uint8_t>(cmd.params[0]);
        if (mode == 0 || mode == 2)
        { // 0 = OLED, 2 = both
            clearDisplay();
        }
        if (mode == 1 || mode == 2)
        { // 1 = LEDs, 2 = both
            fill_solid(_leds, _numLeds, CRGB::Black);
            FastLED.show();
        }
        if (mode == 3)
        { // 3 = full MCU reboot
            void (*resetFunc)(void) = 0;
            resetFunc();
        }
        break;
    }

    default:
        _sendNack(cmd.commandType, "Unknown");
        break;
    }
}
