#pragma once

#include "DPadWidget.h"
#include "JoystickWidget.h"
#include "json.hpp"
#include "opx/core/OpxSession.h"
#include <Gorgon/Animation.h>
#include <Gorgon/Animation/ControlledTimer.h>
#include <Gorgon/GL.h>
#include <Gorgon/GL/OpenGL.h>
#include <Gorgon/Graphics/Animations.h>
#include <Gorgon/Graphics/Bitmap.h>
#include <Gorgon/Graphics/Layer.h>
#include <Gorgon/Graphics/TextureAnimation.h>
#include <Gorgon/Input/Layer.h>
#include <Gorgon/Layer.h>
#include <Gorgon/UI/Organizers/Flow.h>
#include <Gorgon/UI/Organizers/List.h>
#include <Gorgon/UI/Window.h>
#include <Gorgon/Widgets/Button.h>
#include <Gorgon/Widgets/Composer.h>
#include <Gorgon/Widgets/DialogWindow.h>
#include <Gorgon/Widgets/GeometryBoxes.h>
#include <Gorgon/Widgets/Label.h>
#include <Gorgon/Widgets/Layerbox.h>
#include <Gorgon/Widgets/Panel.h>
#include <Gorgon/Widgets/Textbox.h>
#include <Gorgon/Widgets/Window.h>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace UI = Gorgon::UI;
namespace Widgets = Gorgon::Widgets;
using namespace Gorgon::UI::literals;
using json = nlohmann::json;

class Application {
public:
  Application(UI::Window &window);
  void Init3D();
  void Update3DView();
  void UpdateCameraView();
  bool Quit();

private:
  unsigned int fbo3D = 0;
  unsigned int colorTex3D = 0;
  unsigned int depthRb3D = 0;
  unsigned int shaderProgram3D = 0;
  float modelRotation = 0.0f;
  OpxSession opxSession;
  std::map<uint8_t, std::map<uint16_t, Gorgon::Widgets::Label *>>
      activeTelemetryLabels;

  struct RenderBatch {
    unsigned int vao;
    unsigned int vbo;
    int vertexCount;
    unsigned int textureID;
  };
  std::vector<RenderBatch> modelBatches;

  int renderW = 750;
  int renderH = 450;

  Gorgon::Graphics::Bitmap model3DBitmap;

  void buildMainContent();
  void buildTelemetry();
  void buildNavBar();
  void updateNavBarGraphics();
  void buildHUD();
  void applyControlMode();
  void drawJoystick(Gorgon::Graphics::Layer &layer, int centerX, int centerY,
                    float knobOffsetX, float knobOffsetY);
  void ShowSettingsDialog();
  void updateControlSizes(float scaleMultiplier);
  void dispatchCommand(const std::string &cmd,
                       const std::vector<std::string> &args);

  Widgets::Panel mainPanel;
  Widgets::Panel topNavBarPanel;
  Widgets::Panel topTelemetryPanel;
  Widgets::Panel bottomContentPanel;

  UI::Organizers::Flow topNavBarOrganizer;
  UI::Organizers::Flow mainOrganizer;
  UI::Organizers::Flow topTelemetryOrganizer;
  Widgets::Label navBarTitleLabel;
  Widgets::Layerbox navBarLeftSpacer;
  Widgets::Button btnDashboard, btnAINav, btnModules, btnSettings, btnLeftJoy,
      btnRightJoy;
  Widgets::Layerbox navBarDisplay;
  Gorgon::Graphics::Layer navBarLayer;
  Gorgon::Graphics::Bitmap profilePic;

  Widgets::Label lblSpeed, lblBattery, lblIMU, lblGPS;
  Widgets::Layerbox telemetrySpacer;

  Widgets::Layerbox cameraFeed;
  Gorgon::Graphics::Layer modelLayer;
  bool is3DViewActive = false;

  Widgets::Label lblMoveControl, lblArmControl;
  Gorgon::Graphics::Layer leftJoyLayer, rightJoyLayer;
  Gorgon::Graphics::Bitmap joyBaseTx, joyKnobTx;
  Gorgon::Input::Layer mouseInputLayer;

  bool isLeftDragging = false;
  float leftKnobX = 0.0f, leftKnobY = 0.0f;

  bool isRightDragging = false;
  float rightKnobX = 0.0f, rightKnobY = 0.0f;

  Widgets::Button btnMoveUpFine, btnMoveDownFine, btnMoveLeftFine,
      btnMoveRightFine;
  Widgets::Button btnMoveUpCoarse, btnMoveDownCoarse, btnMoveLeftCoarse,
      btnMoveRightCoarse;

  Widgets::Button btnArmUpFine, btnArmDownFine, btnArmLeftFine, btnArmRightFine;
  Widgets::Button btnArmUpCoarse, btnArmDownCoarse, btnArmLeftCoarse,
      btnArmRightCoarse;

  Widgets::Button btnEStop, btnBoost, btnLights;
  Widgets::Button btnToggleView;
  Widgets::Button btnToggleMode;
  bool isJoystickMode = false;

  JoystickWidget leftJoystick;
  DPadWidget leftDPad;

  JoystickWidget rightJoystick;
  DPadWidget rightDPad;

  Gorgon::Graphics::Bitmap cameraBitmap;
  Gorgon::Graphics::Layer cameraLayer;
  Widgets::DialogWindow settingsModal{"SYSTEM SETTINGS"};
  Widgets::Label lblControlSize;

  Widgets::Button btnSizeSmall;
  Widgets::Button btnSizeNormal;
  Widgets::Button btnSizeLarge;
  float currentControlScale = 1.0f;

  Widgets::DialogWindow connectionModal{"ESTABLISH CONNECTION"};
  Widgets::Label lblStatus;
  Widgets::Label lblDeviceList;
  Widgets::Button btnConnect;
  bool isConnected = false;
  Gorgon::Widgets::DialogWindow modulesModal{"HARDWARE MODULES"};
  Gorgon::Widgets::Label lblModuleList;
  Gorgon::Widgets::Label lblConnectionStatus;
  void buildModulesMenu();
  void updateTelemetryText();

  void buildConnectionScreen();
  void buildSettingsMenu();
  void buildDynamicDashboard();
  void buildDPadSection(Gorgon::UI::Organizers::Flow *panel,
                        const std::string &controls);
  void buildSlidersSection(Gorgon::UI::Organizers::Flow *panel,
                           const json &controls);
  void buildButtonsSection(Gorgon::UI::Organizers::Flow *panel,
                           const json &controls);
  void buildTelemetrySection(Gorgon::UI::Organizers::Flow *panel,
                             const json &keys);
  void buildTopNavigation();
  void ShowParameterDialog(const std::string &command, const json &params,
                           std::function<void(const std::vector<std::string> &)>
                               onExecute = nullptr);
  std::vector<DPadWidget *> dynamicDPads;
  std::vector<JoystickWidget *> dynamicJoysticks;
  std::vector<Gorgon::Widgets::Button *> dynamicButtons;
  Gorgon::Widgets::Button *refToggleModeBtn = nullptr;
  Gorgon::Widgets::Button *refToggleViewBtn = nullptr;

  bool showingCamera = false;

  UI::Window &window;
};