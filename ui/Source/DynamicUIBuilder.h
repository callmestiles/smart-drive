#pragma once
#include "json.hpp"
#include "opx/core/OpxSession.h"
#include <Gorgon/UI/Organizers/Flow.h>
#include <Gorgon/Widgets/Panel.h>
#include <string>

using json = nlohmann::json;

class DynamicUIBuilder {
public:
  static Gorgon::Widgets::Panel *
  BuildDevicePanel(OpxSession &session, uint8_t transportID,
                   const json &hardwareJson, const json &uiManifest,
                   std::map<uint16_t, Gorgon::Widgets::Label *> &outLabelMap);

private:
  static void
  BuildTelemetry(Gorgon::Widgets::Panel *panel, const json &hardwareJson,
                 const json &uiOverrides,
                 std::map<uint16_t, Gorgon::Widgets::Label *> &outLabelMap);
  static void BuildCommands(Gorgon::Widgets::Panel *panel, OpxSession &session,
                            uint8_t transportID, const json &hardwareJson,
                            const json &uiOverrides); // <-- NEW

  // NEW: The Master Router Function
  static void RouteCommand(OpxSession &session, uint8_t typeShift,
                           uint8_t transportID, const std::string &cmdName);
};