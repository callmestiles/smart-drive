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
    void buildSidebar();
    void buildMainContent();
    void buildTelemetry();
    void buildManualControls();
    void buildMediaFeeds();
    void buildNavBar();
    void updateNavBarGraphics();

    Widgets::Panel           sidebarPanel;
    Widgets::Panel           mainPanel;
    Widgets::Panel           topTelemetryPanel;
    Widgets::Panel           bottomContentPanel;
    Widgets::Panel           controlsPanel;
    Widgets::Panel           mediaPanel;
    Widgets::Panel           topNavBarPanel;

    UI::Organizers::Flow     topNavBarOrganizer;
    UI::Organizers::Flow     sidebarOrganizer;
    UI::Organizers::Flow     mainOrganizer;
    UI::Organizers::Flow     topTelemetryOrganizer;
    UI::Organizers::Flow     bottomContentOrganizer;
    UI::Organizers::Flow     controlsOrganizer;
    UI::Organizers::Flow     mediaOrganizer;

    // ── NATIVE LABELS FOR TEXT (Safe & Reliable) ──────────────
    Widgets::Label           sidebarLogoLabel;
    Widgets::Label           navBarTitleLabel;
    Widgets::Label           lblSpeed, lblBattery, lblIMU, lblGPS;
    // ──────────────────────────────────────────────────────────

    Widgets::Button          btnDashboard, btnAINav, btnModules, btnSettings;
    Widgets::Button          btnPickUp, btnScan, btnLights, btnProbe;
    Widgets::Button          btnEmergencyStop;

    Widgets::Layerbox        navBarDisplay;
    Gorgon::Graphics::Layer  navBarLayer;
    Gorgon::Graphics::Bitmap profilePic;

    Widgets::Layerbox        cameraFeed;
    Gorgon::Graphics::Layer  cameraLayer;

    Widgets::Layerbox        vehicleModel;
    Gorgon::Graphics::Layer  vehicleLayer;
    Widgets::Layerbox        gap1, gap2, gap3;

    UI::Window              &window;
};