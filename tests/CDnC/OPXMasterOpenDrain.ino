# include <SmartDrive.h>

// static const char* state_str(cdnc_slave_state_t s) {
//     switch (s) {
//         case CDNC_SLAVE_OFFLINE: return "off";
//         case CDNC_SLAVE_ONLINE:  return "ON";
//         case CDNC_SLAVE_WAKING:  return "WAKE";
//         default:                 return "?";
//     }
// }


// void setup() {
//     Serial.begin(115200);
//     cdnc_init();
//     cdnc_send_byte(0, 0xA5);
//     cdnc_send_byte(1, 0xA5);
//     delay(2000);
// }

// //Master loop with detection visible
// void loop() {
//     static uint32_t counter = 0;
//     static cdnc_slave_state_t prev_state[CDNC_MAX_SLAVES] = {CDNC_SLAVE_OFFLINE};

//     cdnc_send_byte(0, 0xA5);
//     cdnc_send_byte(1, 0xA5);

//     uint16_t valid = cdnc_exchange();

//     for (uint8_t s = 0; s < CDNC_MAX_SLAVES; s++) {
//     cdnc_slave_state_t cur = cdnc_slave_state_get(s);
//     if (cur != prev_state[s]) {
//         Serial.print("ex#"); Serial.print(counter);
//         Serial.print(" slave "); Serial.print(s);
//         Serial.print(" "); Serial.print(state_str(prev_state[s]));
//         Serial.print(" -> "); Serial.println(state_str(cur));
//         prev_state[s] = cur;
//     }
// }

//     uint8_t b0 = 0, b1 = 0;
//     cdnc_recv_byte(0, &b0);
//     cdnc_recv_byte(1, &b1);

//     if (counter % 100 == 0) {
//         Serial.print("ex#"); Serial.print(counter);
//         Serial.print(" valid=0x"); Serial.print(valid, HEX);
//         Serial.print(" alive=0x"); Serial.print(cdnc_alive_mask(), HEX);
//         Serial.print(" s0="); Serial.print(cdnc_slave_alive(0) ? "ON" : "off");
//         Serial.print(" s1="); Serial.print(cdnc_slave_alive(1) ? "ON" : "off");
//         Serial.println();
//     }

//     counter++;
//     delayMicroseconds(CDNC_GAP_US);

// }

// master_firmware.ino
// STM32F407VET — OPX-level integration test
// Sequence: boot → discovery → wait for SEND_ID replies → send test commands

#define DEBUG_CDNC 1

// ─── Global middleware objects ─────────────────────────────────────────────────

BinaryEncoder            encoder;
TransportManager         transportManager;
CommunicationManager     comms(&encoder, &transportManager);
CDnCManager              cdncManager;
IndicatorBoardController indicatorBoard(comms);

// ─── Device map ───────────────────────────────────────────────────────────────
// Populated during discovery. Tracks which slave slots have identified
// themselves as IndicatorBoards (or any other device type in future).

struct SlotInfo {
    bool     present          = false;
    uint8_t  id               = 0;
    uint8_t  protocolRevision = 0;
    uint16_t capabilities     = 0;
};

static SlotInfo deviceMap[CDNC_MAX_SLAVES];

// ─── State machine ────────────────────────────────────────────────────────────

enum class MasterState {
    WAIT_FOR_SLAVES,    // waiting for at least one slave to come ONLINE
    DISCOVERY,          // broadcast DISCOVERY, wait for SEND_ID replies
    WAIT_DISCOVERY,     // collecting SEND_ID responses for a short window
    RUNNING,            // normal operation — sending test commands
};

static MasterState state          = MasterState::WAIT_FOR_SLAVES;
static uint32_t    stateEnteredAt = 0;

static void enterState(MasterState s) {
    state          = s;
    stateEnteredAt = millis();
}

// ─── Callbacks ────────────────────────────────────────────────────────────────

static void onCommand(const Command& cmd, const uint8_t& seqNum,
                      uint8_t srcID, void*)
{
    // Master doesn't normally receive commands in this test,
    // but log if something unexpected arrives.
    Serial.print("[WARN] unexpected command from slave ");
    Serial.print(srcID);
    Serial.print(" type=0x");
    Serial.println(cmd.commandType, HEX);
}

static void onResponse(const CommandResponse& r, uint8_t srcID, void*)
{
    Serial.print("[RESP] slave="); Serial.print(srcID);
    Serial.print(" cmd=0x");      Serial.print(r.commandType, HEX);
    Serial.print(" status=");     Serial.println((uint8_t)r.status);

    if (r.commandType == IndicatorBoardCommandType::SEND_ID) {
        // SEND_ID response — slave has identified itself.
        // The params carrying id/protocolRevision/capabilities are encoded
        // inside the command that the slave sent back, not in the response
        // status field. For now we mark the slot present by transport ID.
        if (srcID < CDNC_MAX_SLAVES) {
            deviceMap[srcID].present = true;
            Serial.print("[DISC] slave "); Serial.print(srcID);
            Serial.println(" identified as IndicatorBoard");
        }
    }
}

static void onTelemetry(const Telemetry& t, uint8_t srcID, void*)
{
    Serial.print("[TELEM] slave="); Serial.print(srcID);
    Serial.print(" sourceID=0x"); Serial.println(t.sourceID, HEX);
}

// ─── Helpers ──────────────────────────────────────────────────────────────────

static uint8_t firstPresentSlot() {
    for (uint8_t i = 0; i < CDNC_MAX_SLAVES; i++) {
        if (deviceMap[i].present) return i;
    }
    return 0xFF;   // none found
}

static bool anySlavePresent() {
    return firstPresentSlot() != 0xFF;
}

// ─── Setup ────────────────────────────────────────────────────────────────────

void setup() {
    Serial.begin(115200);
    while (!Serial) delay(10);
    Serial.println("=== STM32F407 OPX master ===");

    cdnc_init();
    cdncManager.init(&transportManager);

    comms.onCommandReceived(onCommand,   nullptr);
    comms.onResponseReceived(onResponse, nullptr);
    comms.onTelemetryReceived(onTelemetry, nullptr);

    enterState(MasterState::WAIT_FOR_SLAVES);
    Serial.println("[BOOT] waiting for slaves to come online...");
}

// ─── Loop ─────────────────────────────────────────────────────────────────────

void loop() {
    // Drive the physical bus every iteration.
    // This must run regardless of middleware state.
    cdnc_exchange();
    delayMicroseconds(CDNC_GAP_US);

    // Drain RX buffers and surface completed OPX frames.
    // Fires onResponse / onCommand / onTelemetry callbacks as frames arrive.
    comms.listen();
    comms.processCommands();
    comms.processResponses();

    // Diagnostic counter
    static uint32_t exchCount = 0;
    static uint32_t lastReport = 0;
    exchCount++;
    if (millis() - lastReport >= 1000) {
        Serial.print("[LOOP] exchanges/sec: ");
        Serial.println(exchCount);
        exchCount = 0;
        lastReport = millis();
    }
    // ── State machine ──────────────────────────────────────────────────────────

    switch (state) {

    case MasterState::WAIT_FOR_SLAVES:
        // Wait until CDnC detection sees at least one slave ONLINE.
        // cdnc_update_detection() runs inside cdnc_exchange() so alive_mask
        // is always fresh after the exchange call above.
        if (cdnc_alive_mask() != 0) {
            Serial.print("[BOOT] slave(s) online, mask=0x");
            Serial.println(cdnc_alive_mask(), HEX);
            enterState(MasterState::DISCOVERY);
        }
        break;

    case MasterState::DISCOVERY:
        // Broadcast DISCOVERY to all 16 slave slots simultaneously.
        // CDnCTransport(CDNC_SLAVE_BROADCAST).send() enqueues to all 16 TX slots.
        Serial.println("[DISC] broadcasting DISCOVERY...");
        indicatorBoard.discovery(CDNC_TRANSPORT_ID_BROADCAST);
        enterState(MasterState::WAIT_DISCOVERY);
        break;

    case MasterState::WAIT_DISCOVERY: {
        // Collect SEND_ID responses for 500ms.
        // onResponse() populates deviceMap[] as replies arrive.
        const uint32_t DISCOVERY_WINDOW_MS = 500;
        if (millis() - stateEnteredAt >= DISCOVERY_WINDOW_MS) {
            if (anySlavePresent()) {
                Serial.println("[DISC] discovery complete");
                enterState(MasterState::RUNNING);
            } else {
                // No responses — retry discovery
                Serial.println("[DISC] no responses, retrying...");
                enterState(MasterState::DISCOVERY);
            }
        }
        break;
    }

    case MasterState::RUNNING: {
        // Send test commands to the first discovered IndicatorBoard.
        // Each command fires once, 1 second apart.
        static uint8_t  testStep      = 0;
        static uint32_t lastStepAt    = 0;
        const  uint32_t STEP_DELAY_MS = 1000;

        if (millis() - lastStepAt < STEP_DELAY_MS) break;
        lastStepAt = millis();

        uint8_t slot = firstPresentSlot();
        if (slot == 0xFF) {
            Serial.println("[WARN] no slaves present, re-running discovery");
            enterState(MasterState::DISCOVERY);
            break;
        }

        switch (testStep) {
        case 0:
            Serial.print("[TEST] BEEP 500ms → slave "); Serial.println(slot);
            indicatorBoard.beep(500, slot);
            break;
        case 1:
            Serial.print("[TEST] LED_SET_BLOCK red → slave "); Serial.println(slot);
            indicatorBoard.ledSetBlock(0xF800, slot);   // RGB565 red
            break;
        case 2:
            Serial.print("[TEST] OLED_CLEAR → slave "); Serial.println(slot);
            indicatorBoard.oledClear(slot);
            break;
        case 3: {
          Serial.print("[TEST] OLED_PRINT_STR → slave "); Serial.println(slot);
          indicatorBoard.oledPrintStr(0, 0, "Hello OPX", slot);
          // uint32_t before = cdnc_write_ptr(0);
          // comms.
          // uint32_t after = cdnc_write_ptr(0);
          // Serial.print("[DBG] OLED_PRINT_STR slots consumed: ");
          // Serial.println(after - before);
          break;
      }
        case 4:
            Serial.print("[TEST] OLED_REFRESH → slave "); Serial.println(slot);
            indicatorBoard.oledRefresh(slot);
            break;
        case 5:
            Serial.print("[TEST] LED_SET_BLOCK off → slave "); Serial.println(slot);
            indicatorBoard.ledSetBlock(0x0000, slot);
            break;
        default:
            // Cycle back to step 0 to repeat the sequence
            testStep = 0;
            break;
        }

        if (testStep <= 5) testStep++;
        break;
    }

    }   // switch(state)
}

// void loop() {
//     static uint32_t counter = 0;
    
//     // Send a known test byte to slave 0
//     // cdnc_send_byte(0, 0xA5);  // 0b10100101
    
//     uint16_t valid = cdnc_exchange();
    
//     // Try to read response from slave
//     uint8_t response = 0;
//     bool hasData = cdnc_recv_byte(0, &response);
    
//     if (counter % 50 == 0) {
//         Serial.print("ex#"); Serial.print(counter);
//         Serial.print(" valid=0x"); Serial.print(valid, HEX);
//         Serial.print(" alive=0x"); Serial.print(cdnc_alive_mask(), HEX);
//         if (hasData) {
//             Serial.print(" rx=0x"); Serial.print(response, HEX);
//         }
//         Serial.println();
//     }
//
//     counter++;
//     delayMicroseconds(CDNC_GAP_US);
// }