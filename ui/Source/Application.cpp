#include "Application.h"
#include <Gorgon/Graphics/BlankImage.h>

Application::Application(UI::Window &window) : window(window) {

    window.Add(sidebarPanel);
    sidebarPanel.SetInteriorWidth(7_u);
    sidebarPanel.SetHeight(100_perc);
    sidebarPanel.AttachOrganizer(sidebarOrganizer);
    buildSidebar();

    window.AddNextTo(mainPanel);
    mainPanel.SetWidth(window.GetInteriorSize().Width - mainPanel.GetCurrentLocation().X);
    mainPanel.SetHeight(100_perc);
    mainPanel.AttachOrganizer(mainOrganizer);
    
    buildMainContent();

    window.ResizedEvent.Register([this] {
        mainPanel.SetWidth(this->window.GetInteriorSize().Width - mainPanel.GetCurrentLocation().X);
        bottomContentPanel.SetHeight(mainPanel.GetInteriorSize().Height - bottomContentPanel.GetCurrentLocation().Y);
        mediaPanel.SetWidth(bottomContentPanel.GetInteriorSize().Width - mediaPanel.GetCurrentLocation().X);
        telemetryDisplay.SetWidth(100_perc);
        updateTelemetryGraphics();
    });
}

void Application::buildSidebar() {
    btnDashboard.Text = "Dashboard";      // H for Home
    btnAINav.Text     = "AI Navigation";  
    btnModules.Text   = "Modules";        
    btnSettings.Text  = "Settings";

    btnDashboard.SetHeight(1.2_u);
    btnAINav.SetHeight(1.2_u);
    btnModules.SetHeight(1.2_u);
    btnSettings.SetHeight(1.2_u);

    // 2. Make them almost as long as the sidebar
    // 90_perc fills most of the width but leaves a clean little margin on the edge
    btnDashboard.SetWidth(100_perc);
    btnAINav.SetWidth(100_perc);
    btnModules.SetWidth(100_perc);
    btnSettings.SetWidth(100_perc);
    

    sidebarOrganizer << btnDashboard << sidebarOrganizer.Break
                     << btnAINav << sidebarOrganizer.Break
                     << btnModules << sidebarOrganizer.Break
                     << btnSettings;
}

void Application::buildMainContent() {
    topTelemetryPanel.SetWidth(100_perc);
    topTelemetryPanel.SetHeight(15_u); 
    topTelemetryPanel.AttachOrganizer(topTelemetryOrganizer);
    buildTelemetry();
    bottomContentPanel.SetWidth(100_perc);
    bottomContentPanel.SetHeight(mainPanel.GetInteriorSize().Height - 15);
    bottomContentPanel.AttachOrganizer(bottomContentOrganizer);
    controlsPanel.SetWidth(45_u); 
    controlsPanel.SetHeight(100_perc);
    controlsPanel.AttachOrganizer(controlsOrganizer);
    buildManualControls(); 
    mediaPanel.SetWidth(bottomContentPanel.GetInteriorSize().Width - 45);
    mediaPanel.SetHeight(100_perc);
    mediaPanel.AttachOrganizer(mediaOrganizer);
    buildMediaFeeds();     
    bottomContentOrganizer << controlsPanel << mediaPanel;
    mainOrganizer << topTelemetryPanel 
                  << mainOrganizer.Break
                  << bottomContentPanel;
}

void Application::buildTelemetry() {
    telemetryDisplay.SetWidth(100_perc);
    telemetryDisplay.SetHeight(100_perc);
    telemetryDisplay.GetLayer().Add(telemetryLayer);
    
    topTelemetryOrganizer << telemetryDisplay;
    #ifdef WIN32
        font.LoadFile(Gorgon::OS::GetEnvVar("windir") + "/Fonts/tahoma.ttf", 16);
    #else
        font.LoadFile("/usr/share/fonts/liberation/LiberationSerif-Regular.ttf", 16);
    #endif

    updateTelemetryGraphics();
}

void Application::updateTelemetryGraphics() {
    telemetryLayer.Clear();
    font.Print(telemetryLayer, "Speed: 0 km/h", 20, 20, 200, Gorgon::Graphics::TextAlignment::Left);
    font.Print(telemetryLayer, "Battery: 95%", 250, 20, 200, Gorgon::Graphics::TextAlignment::Left);
    font.Print(telemetryLayer, "IMU Heading: 45.0", 480, 20, 200, Gorgon::Graphics::TextAlignment::Left);
    font.Print(telemetryLayer, "GPS Lat: 35.1503", 710, 20, 200, Gorgon::Graphics::TextAlignment::Left);
}

void Application::buildManualControls() {
    btnPickUp.Text = "Pick Up Object";
    btnScan.Text = "Scan Environment";
    btnLights.Text = "Toggle Lights";
    btnProbe.Text = "Deploy Probe";
    btnEmergencyStop.Text = "Emergency Stop";
    controlsOrganizer << btnPickUp << controlsOrganizer.Break
                      << btnScan << controlsOrganizer.Break
                      << btnLights << controlsOrganizer.Break
                      << btnProbe << controlsOrganizer.Break
                      << btnEmergencyStop;
}

void Application::buildMediaFeeds() {
    cameraFeed.SetWidth(100_perc);
    cameraFeed.SetHeight(50_perc);
    cameraFeed.GetLayer().Add(cameraLayer);
    
    vehicleModel.SetWidth(100_perc);
    vehicleModel.SetHeight(50_perc); 
    vehicleModel.GetLayer().Add(vehicleLayer);
    
    mediaOrganizer << cameraFeed << mediaOrganizer.Break 
                   << vehicleModel;
}

bool Application::Quit() {
    return true;
}