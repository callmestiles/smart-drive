#include "crow.h"
#include "json.hpp"
#include "smartdrive/core/OpxSession.h"

// 1. Include specific generated controllers and telemetry IDs as per docs
#include "smartdrive/generated/EspController.h"
#include "smartdrive/generated/IndicatorBoardController.h"
#include "smartdrive/generated/TelemetrySourceIDs.h"

#include <iostream>
#include <mutex>
#include <string>
#include <unordered_set>

using json = nlohmann::json;

// =================================================================
// THE DISPATCHER (Translates JSON strings to typed C++ methods)
// =================================================================
void dispatchCommandToRover(OpxSession &session, const std::string &cmd,
                            const std::vector<std::string> &args) {
  // 2. Fetch the typed controllers safely (Section 5)
  auto &esp = session.getDevice<EspController>();
  auto &indicator = session.getDevice<IndicatorBoardController>();

  // 3. Manually map string commands to typed methods (Section 7)
  if (cmd == "TURNON_BUILTIN_LED") {
    esp.turnonBuiltinLed();
  } else if (cmd == "TURNOFF_BUILTIN_LED") {
    esp.turnoffBuiltinLed();
  } else if (cmd == "OLED_PRINT_STR" && args.size() >= 3) {
    // Expected args: x, y, string
    try {
      int x = std::stoi(args[0]);
      int y = std::stoi(args[1]);
      indicator.oledPrintStr(x, y, args[2].c_str());
      indicator.oledRefresh(); // Usually needed after printing
    } catch (...) {
      std::cerr << "[ERROR] Invalid arguments for OLED_PRINT_STR" << std::endl;
    }
  } else if (cmd == "OLED_CLEAR") {
    indicator.oledClear();
    indicator.oledRefresh();
  } else if (cmd == "BEEP" && args.size() >= 1) {
    try {
      indicator.beep(std::stoi(args[0]));
    } catch (...) {
      std::cerr << "[ERROR] Invalid arguments for BEEP" << std::endl;
    }
  }
  // TODO: Add your joystick/D-pad mappings here using your specific
  // MotorController else if (cmd == "DRIVE_ANALOG" && args.size() >= 2) { ... }
}

// =================================================================
// THE WEB SERVER
// =================================================================
int main() {
  crow::SimpleApp app;
  std::mutex mtx;
  std::unordered_set<crow::websocket::connection *> users;

  // 4. Initialize session and keep it alive (Section 5)
  OpxSession session;

  // 5. Setup Telemetry BEFORE or AFTER connecting (Section 8)
  session.onTelemetry([&](const Telemetry &t, uint8_t srcID) {
    json telemetryData;
    telemetryData["type"] = "telemetry";
    telemetryData["sourceID"] = t.sourceID;

    // 6. Use static_cast based on the specific sourceID to extract value
    // (Section 8)
    if (t.sourceID == TelemetrySource::EspTelemetrySource::BOARD_TEMPERATURE) {
      telemetryData["value"] = static_cast<float>(t);
    } else if (t.sourceID ==
               TelemetrySource::EspTelemetrySource::BOARD_VOLTAGE) {
      telemetryData["value"] = static_cast<uint8_t>(t);
    } else {
      // Unhandled telemetry type
      return;
    }

    std::string jsonString = telemetryData.dump();

    std::lock_guard<std::mutex> lock(mtx);
    for (auto *user : users) {
      user->send_text(jsonString);
    }
  });

  // 7. Connect to the device via WiFi (Section 6)
  std::cout << "[SYSTEM] Connecting to Rover..." << std::endl;
  if (session.connectWiFi("192.168.12.59", 9000)) {
    std::cout << "[SYSTEM] Connected successfully!" << std::endl;
    // Registry initialization is optional, only needed if you want to
    // introspect commands
    session.registry().initialize();
  } else {
    std::cerr << "[SYSTEM] Failed to connect to Rover." << std::endl;
  }

  // 8. Setup the WebSocket Route
  CROW_WEBSOCKET_ROUTE(app, "/ws")
      .onopen([&](crow::websocket::connection &conn) {
        std::lock_guard<std::mutex> lock(mtx);
        users.insert(&conn);
        std::cout << "[WEB] Client connected!" << std::endl;
      })
      .onclose([&](crow::websocket::connection &conn, const std::string &reason,
                   uint16_t code) {
        std::lock_guard<std::mutex> lock(mtx);
        users.erase(&conn);
        std::cout << "[WEB] Client disconnected. Code: " << code << std::endl;
      })
      .onmessage([&](crow::websocket::connection & /*conn*/,
                     const std::string &data, bool is_binary) {
        try {
          json req = json::parse(data);
          std::string cmd = req["cmd"];

          std::vector<std::string> args;
          if (req.contains("args")) {
            for (const auto &arg : req["args"]) {
              args.push_back(arg.get<std::string>());
            }
          }

          // Fire the command using our manual dispatcher
          dispatchCommandToRover(session, cmd, args);

        } catch (const std::exception &e) {
          std::cerr << "[ERROR] Invalid JSON from web: " << e.what()
                    << std::endl;
        }
      });

  std::cout << "[SYSTEM] Starting Web Bridge on port 8080..." << std::endl;
  app.port(8080).multithreaded().run();

  // session automatically disconnects upon going out of scope (Section 6)
}