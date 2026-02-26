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
        sidebarPanel.SetHeight(this->window.GetInteriorSize().Height);
        mainPanel.SetHeight(this->window.GetInteriorSize().Height);
        mainPanel.SetWidth(this->window.GetInteriorSize().Width - mainPanel.GetCurrentLocation().X);
        
        bottomContentPanel.SetHeight(mainPanel.GetInteriorSize().Height - 13);
        navBarDisplay.SetWidth(topNavBarPanel.GetInteriorSize().Width - 250); 
        updateNavBarGraphics();

        // ── NEW: Keep HUD overlay buttons pinned to the right edge ──
        int rightEdgeX = mainPanel.GetInteriorSize().Width - 60; // 60px padding from the right
        
        // Move(X, Y) places them relative to the bottomContentPanel!
        btnGearP.Move(rightEdgeX, 30);
        btnGearR.Move(rightEdgeX, 180);
        btnGearN.Move(rightEdgeX, 330);
        btnGearD.Move(rightEdgeX, 480);
    });
}

void Application::buildSidebar() {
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
    
    sidebarOrganizer << sidebarLogoLabel << sidebarOrganizer.Break
                     << btnDashboard << sidebarOrganizer.Break
                     << btnAINav << sidebarOrganizer.Break
                     << btnModules << sidebarOrganizer.Break
                     << btnSettings;
}

void Application::buildMainContent() {
    topNavBarPanel.SetWidth(100_perc);
    topNavBarPanel.SetHeight(3_u); 
    topNavBarPanel.AttachOrganizer(topNavBarOrganizer);
    buildNavBar();

    topTelemetryPanel.SetWidth(100_perc);
    topTelemetryPanel.SetHeight(10_u); 
    topTelemetryPanel.AttachOrganizer(topTelemetryOrganizer);
    buildTelemetry();
    
    bottomContentPanel.SetWidth(100_perc);
    bottomContentPanel.SetHeight(mainPanel.GetInteriorSize().Height - 13);

    buildHUD(); 
    
    mainOrganizer << topNavBarPanel 
                  << mainOrganizer.Break
                  << topTelemetryPanel 
                  << mainOrganizer.Break
                  << bottomContentPanel;
}
void Application::buildNavBar() {
    navBarTitleLabel.SetText("SmartDrive Commander");
    navBarTitleLabel.SetHeight(100_perc);
    
    navBarDisplay.SetHeight(100_perc);
    navBarDisplay.GetLayer().Add(navBarLayer);
    
    topNavBarOrganizer << navBarTitleLabel << navBarDisplay;

    profilePic.Import("profile.png"); 
    profilePic.Prepare(); 

    updateNavBarGraphics();
}

void Application::updateNavBarGraphics() {
    navBarLayer.Clear();
    
    if (profilePic.HasData()) {
        int rightAlignX = mainPanel.GetInteriorSize().Width - 60;
        profilePic.Draw(navBarLayer, rightAlignX, 5); 
    }
}

void Application::buildTelemetry() {
    lblSpeed.SetText("Speed: 0 km/h");
    lblBattery.SetText("   Battery: 95%");
    lblIMU.SetText("   IMU Heading: 45.0");
    lblGPS.SetText("   GPS Lat: 35.1503");
    
    topTelemetryOrganizer << lblSpeed << lblBattery << lblIMU << lblGPS;
}


void Application::buildHUD() {
    // 1. Setup the Camera Background
    cameraFeed.SetWidth(100_perc);
    cameraFeed.SetHeight(100_perc);
    cameraFeed.GetLayer().Add(cameraLayer);
    bottomContentPanel.Add(cameraFeed); 

    // 2. Setup the Gear Buttons
    btnGearP.Text = "P";
    btnGearR.Text = "R";
    btnGearN.Text = "N";
    btnGearD.Text = "D";

    btnGearP.SetWidth(3_u);
    btnGearP.SetHeight(3_u);
    btnGearR.SetWidth(3_u);
    btnGearR.SetHeight(3_u);
    btnGearN.SetWidth(3_u);
    btnGearN.SetHeight(3_u);
    btnGearD.SetWidth(3_u);
    btnGearD.SetHeight(3_u);

    // ── NEW: Set their initial positions immediately! ──
    // On a 1024px wide screen, X=930 pins them nicely to the right edge.
    // The Y spacing is tightened to 80px apart so they don't fall off the screen.
    btnGearP.Move(6_u, 0);
    btnGearR.Move(6_u, 3);
    btnGearN.Move(6_u, 6);
    btnGearD.Move(6_u, 9);

    // Add them to the panel AFTER moving them
    bottomContentPanel.Add(btnGearP);
    bottomContentPanel.Add(btnGearR);
    bottomContentPanel.Add(btnGearN);
    bottomContentPanel.Add(btnGearD);
}
bool Application::Quit() {
    return true;
}