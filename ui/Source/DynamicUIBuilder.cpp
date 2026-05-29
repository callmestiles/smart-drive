#include "DynamicUIBuilder.h"
#include "Application.h"

// --- NEW: Include your generated middleware controllers ---
#include "opx/generated/EspController.h"
#include "opx/generated/IndicatorBoardController.h"
// Assuming you have TempBoardController generated as well
// #include "opx/generated/TempBoardController.h"

#include <Gorgon/Widgets/Button.h>
#include <Gorgon/Widgets/Checkbox.h>
#include <Gorgon/Widgets/Label.h>
#include <iostream>

using namespace Gorgon;

// 1. Update the signature here
Gorgon::Widgets::Panel *DynamicUIBuilder::BuildDevicePanel(
    OpxSession &session, uint8_t transportID, const json &hardwareJson,
    const json &uiManifest,
    std::map<uint16_t, Gorgon::Widgets::Label *> &outLabelMap) {
  auto *panel = new Gorgon::Widgets::Panel();
  panel->SetWidth(100_perc);

  json uiOverrides = json::object();
  uint8_t typeShift = hardwareJson.value("typeShift", 255);

  if (uiManifest.contains("deviceOverrides")) {
    for (const auto &device : uiManifest["deviceOverrides"]) {
      if (device["typeShift"] == typeShift) {
        uiOverrides = device;
        break;
      }
    }
  }

  auto *title = new Gorgon::Widgets::Label();
  title->SetText("--- " + hardwareJson.value("device", "Unknown Device") +
                 " ---");
  title->SetHeight(4_u);
  panel->Add(*title);

  BuildTelemetry(panel, hardwareJson, uiOverrides, outLabelMap);

  // 2. Pass transportID to BuildCommands
  BuildCommands(panel, session, transportID, hardwareJson, uiOverrides);

  return panel;
}

// (BuildTelemetry stays exactly the same as before)
void DynamicUIBuilder::BuildTelemetry(
    Gorgon::Widgets::Panel *panel, const json &hardwareJson,
    const json &uiOverrides,
    std::map<uint16_t, Gorgon::Widgets::Label *> &outLabelMap) {
  if (!hardwareJson.contains("telemetry"))
    return;

  for (const auto &tel : hardwareJson["telemetry"]) {
    std::string telName = tel["name"].get<std::string>();
    uint16_t telId = tel["id"].get<uint16_t>(); // <-- GET THE ID

    auto *lbl = new Gorgon::Widgets::Label();

    panel->Add(*lbl);
    outLabelMap[telId] = lbl;
  }
  // ... keep your existing code here ...
}

// 3. Update the signature and wire up the Click Events!
void DynamicUIBuilder::BuildCommands(Gorgon::Widgets::Panel *panel,
                                     OpxSession &session, uint8_t transportID,
                                     const json &hardwareJson,
                                     const json &uiOverrides) {
  if (!hardwareJson.contains("commands"))
    return;

  uint8_t typeShift = hardwareJson.value("typeShift", 255);

  for (const auto &cmd : hardwareJson["commands"]) {
    std::string cmdName = cmd["name"].get<std::string>();
    std::string widgetType = "Button";
    std::string labelText = cmdName;

    if (uiOverrides.contains("commandMappings") &&
        uiOverrides["commandMappings"].contains(cmdName)) {
      auto overrideData = uiOverrides["commandMappings"][cmdName];
      if (overrideData.contains("widget"))
        widgetType = overrideData["widget"];
      if (overrideData.contains("label"))
        labelText = overrideData["label"];
    }

    // --- WIRE THE EVENTS ---
    auto clickLambda = [&session, typeShift, transportID, cmdName]() {
      RouteCommand(session, typeShift, transportID, cmdName);
    };

    if (widgetType == "Checkbox") {
      auto *chk = new Gorgon::Widgets::Checkbox();
      chk->Text = labelText;
      chk->SetHeight(4_u);

      // Note: For checkboxes, you might want to send ON when checked, OFF when
      // unchecked. For now, let's tie the click event to the base command.
      chk->ChangedEvent.Register(clickLambda);

      panel->Add(*chk);
    } else if (widgetType == "DangerButton") {
      auto *btn = new Gorgon::Widgets::Button();
      btn->Text = labelText + " [!]";
      btn->SetHeight(5_u);
      btn->ClickEvent.Register(clickLambda);
      panel->Add(*btn);
    } else if (widgetType == "FormDialog") {
      auto *btn = new Gorgon::Widgets::Button();
      btn->Text = labelText + " (Options)";
      btn->SetHeight(5_u);
      // Form Dialogs require parameter inputs before sending.
      btn->ClickEvent.Register([cmdName]() {
        std::cout << "[UI] Open dialog for " << cmdName
                  << " (Requires parameters)\n";
      });
      panel->Add(*btn);
    } else {
      auto *btn = new Gorgon::Widgets::Button();
      btn->Text = labelText;
      btn->SetHeight(5_u);
      btn->ClickEvent.Register(clickLambda);
      panel->Add(*btn);
    }
  }
}

// 4. THE MASTER ROUTER
void DynamicUIBuilder::RouteCommand(OpxSession &session, uint8_t typeShift,
                                    uint8_t transportID,
                                    const std::string &cmdName) {
  std::cout << "[ROUTER] Routing '" << cmdName << "' to typeShift "
            << (int)typeShift << "\n";

  try {
    if (typeShift == 0) {
      // Ask the session for the cached Indicator board controller
      auto &c = session.getDevice<IndicatorBoardController>();

      if (cmdName == "OLED_CLEAR")
        c.oledClear(transportID);
      else if (cmdName == "TURNON_BUILTIN_LED")
        c.turnonBuiltinLed(transportID);
      else if (cmdName == "TURNOFF_BUILTIN_LED")
        c.turnoffBuiltinLed(transportID);
    } else if (typeShift == 1) {
      // Ask the session for the cached ESP board controller
      auto &c = session.getDevice<EspController>();

      if (cmdName == "TURNON_BUILTIN_LED")
        c.turnonBuiltinLed(transportID);
      else if (cmdName == "TURNOFF_BUILTIN_LED")
        c.turnoffBuiltinLed(transportID);
    } else if (typeShift == 2) {
      // Example for TempBoard (uncomment when generated)
      // auto& c = session.getDevice<TempBoardController>();
      // if (cmdName == "LED_RED_ON") c.ledRedOn(transportID);
      // else if (cmdName == "LED_GREEN_ON") c.ledGreenOn(transportID);
    } else {
      std::cerr << "[ROUTER] Unknown typeShift: " << (int)typeShift << "\n";
    }
  } catch (const std::exception &e) {
    std::cerr << "[ROUTER ERROR] Failed to get device: " << e.what() << "\n";
  }
}