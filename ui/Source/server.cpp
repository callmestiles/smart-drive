#include "crow.h"
#include "json.hpp"
#include "opx/core/OpxSession.h"

// 1. Include specific generated controllers and telemetry IDs as per docs
#include "opx/generated/EspController.h"
#include "opx/generated/IndicatorBoardController.h"
#include "opx/generated/TelemetrySourceIDs.h"

#include <iostream>
#include <mutex>
#include <string>
#include <unordered_set>

using json = nlohmann::json;

// =================================================================
// THE DISPATCHER (Translates JSON strings to typed C++ methods)
// =================================================================
void dispatchCommandToRover(OpxSession &session, uint8_t typeShift,
                            uint8_t transportID, const std::string &cmd,
                            const std::vector<std::string> &args) {
  std::cout << "[WEB-ROUTER] Routing '" << cmd << "' to typeShift "
            << (int)typeShift << "\n";

  try {
    if (typeShift == 0) {
      auto &c = session.getDevice<IndicatorBoardController>();
      if (cmd == "OLED_CLEAR")
        c.oledClear(transportID);
      else if (cmd == "TURNON_BUILTIN_LED")
        c.turnonBuiltinLed(transportID);
      else if (cmd == "TURNOFF_BUILTIN_LED")
        c.turnoffBuiltinLed(transportID);
      // Add OLED_PRINT_STR with args parsing if needed
    } else if (typeShift == 1) {
      auto &c = session.getDevice<EspController>();
      if (cmd == "TURNON_BUILTIN_LED")
        c.turnonBuiltinLed(transportID);
      else if (cmd == "TURNOFF_BUILTIN_LED")
        c.turnoffBuiltinLed(transportID);
    }
  } catch (const std::exception &e) {
    std::cerr << "[WEB-ROUTER ERROR] Failed to get device: " << e.what()
              << "\n";
  }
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
    double numericValue = 0.0;

    // Safely unpack the ValueSource
    try {
      switch (t.getType()) {
      case ValueType::FLOAT:
        numericValue = t.unpack<float>();
        break;
      case ValueType::INT16:
        numericValue = t.unpack<int16_t>();
        break;
      case ValueType::UINT16:
        numericValue = t.unpack<uint16_t>();
        break;
      case ValueType::UINT8:
        numericValue = t.unpack<uint8_t>();
        break;
      case ValueType::INT32:
        numericValue = t.unpack<int32_t>();
        break;
      default:
        break; // Ignore strings/empty for simple web plotting
      }
    } catch (...) {
      return;
    }

    json msg = {
        {"type", "telemetry"},
        {"sourceID", t.sourceID},
        {"value", numericValue},
        {"transportID", srcID} // Send the source transport down to the web
    };

    std::string out = msg.dump();
    std::lock_guard<std::mutex> lock(mtx);
    for (auto *u : users) {
      u->send_text(out);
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

          // NEW: Extract routing info (Default to ESP board / Transport 0 if
          // missing)
          uint8_t typeShift = req.value("typeShift", 1);
          uint8_t transportID = req.value("transportID", 0);

          std::vector<std::string> args;
          if (req.contains("args")) {
            for (const auto &arg : req["args"]) {
              args.push_back(arg.get<std::string>());
            }
          }

          // Pass the new routing parameters
          dispatchCommandToRover(session, typeShift, transportID, cmd, args);

        } catch (const std::exception &e) {
          std::cerr << "[ERROR] Invalid JSON from web: " << e.what()
                    << std::endl;
        }
      });

  std::cout << "[SYSTEM] Starting Web Bridge on port 8080..." << std::endl;
  app.port(8080).multithreaded().run();

  // session automatically disconnects upon going out of scope (Section 6)
}