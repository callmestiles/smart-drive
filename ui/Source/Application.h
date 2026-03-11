#pragma once

#include <Gorgon/Animation.h>
#include <Gorgon/Animation/ControlledTimer.h>
#include <Gorgon/Graphics/Animations.h>
#include <Gorgon/Graphics/Layer.h>
#include <Gorgon/Graphics/TextureAnimation.h>
#include <Gorgon/UI/Window.h>
#include <Gorgon/UI/Organizers/Flow.h>
#include <Gorgon/Graphics/Bitmap.h>
#include <Gorgon/Widgets/Composer.h>
#include <Gorgon/Widgets/Label.h>
#include <Gorgon/Widgets/Panel.h>
#include <Gorgon/Widgets/Layerbox.h>
#include <Gorgon/Widgets/Button.h>
#include <Gorgon/Widgets/GeometryBoxes.h>
#include <Gorgon/Widgets/Window.h>
#include <Gorgon/UI/Organizers/List.h>
#include <Gorgon/Widgets/Textbox.h>
#include <Gorgon/Input/Layer.h>
#include <vector>
#include <cmath>    

namespace UI      = Gorgon::UI;
namespace Widgets = Gorgon::Widgets;
using namespace Gorgon::UI::literals;

class Application {
public:
    Application(UI::Window &window);
    bool Quit();

private:
    void buildMainContent();
    void buildTelemetry();
    void buildNavBar();
    void updateNavBarGraphics();
    void buildHUD();

    // Helper Functions for Joystick and Controls
    void applyControlMode(); 
    void drawJoystick(Gorgon::Graphics::Layer& layer, float knobOffsetX, float knobOffsetY);

    Widgets::Panel           mainPanel;
    Widgets::Panel           topNavBarPanel;
    Widgets::Panel           topTelemetryPanel;
    Widgets::Panel           bottomContentPanel;

    UI::Organizers::Flow     topNavBarOrganizer;
    UI::Organizers::Flow     mainOrganizer;
    UI::Organizers::Flow     topTelemetryOrganizer;

    // ── NAVBAR ELEMENTS ──
    Widgets::Label           navBarTitleLabel;
    Widgets::Layerbox        navBarLeftSpacer;
    Widgets::Button          btnDashboard, btnAINav, btnModules, btnSettings;
    Widgets::Layerbox        navBarDisplay;
    Gorgon::Graphics::Layer  navBarLayer;
    Gorgon::Graphics::Bitmap profilePic;

    // ── TELEMETRY ──
    Widgets::Label           lblSpeed, lblBattery, lblIMU, lblGPS;
    Widgets::Layerbox        telemetrySpacer; 

    // ── HUD BACKGROUNDS ──
    Widgets::Layerbox        cameraFeed;
    Gorgon::Graphics::Layer  cameraLayer;
    Gorgon::Graphics::Layer  modelLayer; 
    bool                     is3DViewActive = false; 

    // ── HUD: VIRTUAL JOYSTICKS ──
    Widgets::Label           lblMoveControl, lblArmControl;
    Widgets::Layerbox        leftJoyBox, rightJoyBox;
    Gorgon::Graphics::Layer  leftJoyLayer, rightJoyLayer;
    Gorgon::Graphics::Bitmap joyBaseTx, joyKnobTx;
    Gorgon::Input::Layer mouseInputLayer;
    
    bool  isLeftDragging = false;
    float leftKnobX = 0.0f, leftKnobY = 0.0f;
    
    bool  isRightDragging = false;
    float rightKnobX = 0.0f, rightKnobY = 0.0f;

    // ── HUD: DISCRETE D-PADS (16 Buttons) ──
    Widgets::Button          btnMoveUpFine, btnMoveDownFine, btnMoveLeftFine, btnMoveRightFine;
    Widgets::Button          btnMoveUpCoarse, btnMoveDownCoarse, btnMoveLeftCoarse, btnMoveRightCoarse;

    Widgets::Button          btnArmUpFine, btnArmDownFine, btnArmLeftFine, btnArmRightFine;
    Widgets::Button          btnArmUpCoarse, btnArmDownCoarse, btnArmLeftCoarse, btnArmRightCoarse;

    // ── ACTION & TOGGLE BUTTONS ──
    Widgets::Button          btnEStop, btnBoost, btnLights;
    Widgets::Button          btnToggleView;
    Widgets::Button          btnToggleMode;
    bool                     isJoystickMode = false; // Tracks D-Pad vs Joystick mode

    UI::Window              &window;
};