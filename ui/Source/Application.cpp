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
        // 1. Force the main structural panels to match the new window height
        sidebarPanel.SetHeight(this->window.GetInteriorSize().Height);
        mainPanel.SetHeight(this->window.GetInteriorSize().Height);

        // 2. Recalculate widths
        mainPanel.SetWidth(this->window.GetInteriorSize().Width - mainPanel.GetCurrentLocation().X);
        
        // 3. Recalculate inner content bounds
        bottomContentPanel.SetHeight(mainPanel.GetInteriorSize().Height - bottomContentPanel.GetCurrentLocation().Y);
        mediaPanel.SetWidth(bottomContentPanel.GetInteriorSize().Width - mediaPanel.GetCurrentLocation().X);
        
        // 4. Update the NavBar profile picture container
        navBarDisplay.SetWidth(topNavBarPanel.GetInteriorSize().Width - 250); 
        updateNavBarGraphics();
    });
}

void Application::buildSidebar() {
    // ── 1. Native Label for Sidebar Logo ──
    sidebarLogoLabel.SetText("SmartDrive");
    sidebarLogoLabel.SetHeight(2_u);
    sidebarLogoLabel.SetWidth(100_perc);
    
    btnDashboard.Text = "Dashboard"; 
    btnAINav.Text     = "AI Navigation";  
    btnModules.Text   = "Modules";        
    btnSettings.Text  = "Settings";

    btnDashboard.SetHeight(1.2_u);
    btnAINav.SetHeight(1.2_u);
    btnModules.SetHeight(1.2_u);
    btnSettings.SetHeight(1.2_u);

    btnDashboard.SetWidth(100_perc);
    btnAINav.SetWidth(100_perc);
    btnModules.SetWidth(100_perc);
    btnSettings.SetWidth(100_perc);
    
    // Add the Logo Label FIRST, then the buttons
    sidebarOrganizer << sidebarLogoLabel << sidebarOrganizer.Break
                     << btnDashboard << sidebarOrganizer.Break
                     << btnAINav << sidebarOrganizer.Break
                     << btnModules << sidebarOrganizer.Break
                     << btnSettings;
}

void Application::buildMainContent() {
    topNavBarPanel.SetWidth(100_perc);
    topNavBarPanel.SetHeight(4_u); 
    topNavBarPanel.AttachOrganizer(topNavBarOrganizer);
    buildNavBar();

    topTelemetryPanel.SetWidth(100_perc);
    topTelemetryPanel.SetHeight(15_u); 
    topTelemetryPanel.AttachOrganizer(topTelemetryOrganizer);
    buildTelemetry();
    
    bottomContentPanel.SetWidth(100_perc);
    bottomContentPanel.SetHeight(mainPanel.GetInteriorSize().Height - 19);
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
    
    mainOrganizer << topNavBarPanel 
                  << mainOrganizer.Break
                  << topTelemetryPanel 
                  << mainOrganizer.Break
                  << bottomContentPanel;
}

void Application::buildNavBar() {
    // ── 1. Native Label for App Title ──
    navBarTitleLabel.SetText("SmartDrive Commander");
    navBarTitleLabel.SetHeight(100_perc);
    
    // ── 2. Layerbox purely for the Profile Image ──
    navBarDisplay.SetHeight(100_perc);
    navBarDisplay.GetLayer().Add(navBarLayer);
    
    // Stack them side-by-side
    topNavBarOrganizer << navBarTitleLabel << navBarDisplay;

    profilePic.Import("profile.png"); 
    profilePic.Prepare(); 

    updateNavBarGraphics();
}

void Application::updateNavBarGraphics() {
    navBarLayer.Clear();
    
    if (profilePic.HasData()) {
        // Draw image aligned to the far right of its container
        int rightAlignX = mainPanel.GetInteriorSize().Width - 60;
        profilePic.Draw(navBarLayer, rightAlignX, 5); 
    }
}

void Application::buildTelemetry() {
    // ── Native Labels for Telemetry Data (No more FreeType bugs!) ──
    lblSpeed.SetText("Speed: 0 km/h");
    lblBattery.SetText("   Battery: 95%");
    lblIMU.SetText("   IMU Heading: 45.0");
    lblGPS.SetText("   GPS Lat: 35.1503");
    
    // Just dump them into the Flow organizer, it handles spacing automatically!
    topTelemetryOrganizer << lblSpeed << lblBattery << lblIMU << lblGPS;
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