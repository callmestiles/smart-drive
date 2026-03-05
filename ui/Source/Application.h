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
#include <vector>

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

    // ── NO MORE SIDEBAR! Just the main canvas. ──
    Widgets::Panel           mainPanel;
    Widgets::Panel           topNavBarPanel;
    Widgets::Panel           topTelemetryPanel;
    Widgets::Panel           bottomContentPanel;

    UI::Organizers::Flow     topNavBarOrganizer;
    UI::Organizers::Flow     mainOrganizer;
    UI::Organizers::Flow     topTelemetryOrganizer;

    // NavBar Elements
    Widgets::Label           navBarTitleLabel;
    Widgets::Layerbox        navBarLeftSpacer;
    Widgets::Button          btnDashboard, btnAINav, btnModules, btnSettings;
    Widgets::Layerbox        navBarDisplay;
    Gorgon::Graphics::Layer  navBarLayer;
    Gorgon::Graphics::Bitmap profilePic;

    // Telemetry
    Widgets::Label           lblSpeed, lblBattery, lblIMU, lblGPS;
    Widgets::Layerbox        telemetrySpacer; // Used to push text to the center

    // HUD Elements
    Widgets::Layerbox        cameraFeed;
    Gorgon::Graphics::Layer  cameraLayer;
    
    // ── LEFT D-PAD (Movement) ──
    Widgets::Label           lblMoveControl;
    Widgets::Button          btnMoveUp, btnMoveDown, btnMoveLeft, btnMoveRight;

    // ── RIGHT D-PAD (Arm Control) ──
    Widgets::Label           lblArmControl;
    Widgets::Button          btnArmUp, btnArmDown, btnArmLeft, btnArmRight;
    // ── CENTER ACTION BUTTONS ──
    Widgets::Button          btnEStop, btnBoost, btnLights;
    
    // ── 3D VIEWER TOGGLE ──
    Widgets::Button          btnToggleView;
    Gorgon::Graphics::Layer  modelLayer; // The new layer for the 3D model
    bool                     is3DViewActive = false; // Tracks which view is on screen

    UI::Window              &window;
};