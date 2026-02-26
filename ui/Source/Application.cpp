#include "Application.h"
#include <Gorgon/Graphics/BlankImage.h>

Application::Application(UI::Window &window) : window(window) {

    // Main Panel now takes up the entire window!
    window.Add(mainPanel);
    mainPanel.SetWidth(100_perc);
    mainPanel.SetHeight(100_perc);
    mainPanel.AttachOrganizer(mainOrganizer);
    
    buildMainContent();

    window.ResizedEvent.Register([this] {
        // Let the panels resize themselves! We only move the floating buttons.
        int canvasWidth = this->window.GetInteriorSize().Width;
        int canvasHeight = bottomContentPanel.GetInteriorSize().Height;
        
        // Safety clamp just in case the engine is catching up
        if (canvasHeight < 50) canvasHeight = this->window.GetInteriorSize().Height - 150;

        int rightEdgeX = canvasWidth - 80;
        btnGearP.Move(rightEdgeX, 40);
        btnGearR.Move(rightEdgeX, 120);
        btnGearN.Move(rightEdgeX, 200);
        btnGearD.Move(rightEdgeX, 280);

        int centerX = (canvasWidth / 2) - 150; 
        btnPickUp.Move(centerX, canvasHeight - 60);
        btnLights.Move(centerX + 110, canvasHeight - 60);
        btnEmergencyStop.Move(centerX + 220, canvasHeight - 60);

        updateHUDGraphics();
        updateNavBarGraphics();
    });
}

void Application::buildMainContent() {
    // 1. NavBar takes the top 12% of the screen
    topNavBarPanel.SetWidth(100_perc);
    topNavBarPanel.SetHeight(12_perc); 
    topNavBarPanel.AttachOrganizer(topNavBarOrganizer);
    buildNavBar();

    // 2. Telemetry takes the next 13%
    topTelemetryPanel.SetWidth(100_perc);
    topTelemetryPanel.SetHeight(13_perc); 
    topTelemetryPanel.AttachOrganizer(topTelemetryOrganizer);
    buildTelemetry();
    
    // 3. The HUD Canvas takes the remaining 75%
    bottomContentPanel.SetWidth(100_perc);
    bottomContentPanel.SetHeight(75_perc);
    buildHUD(); 
    
    mainOrganizer << topNavBarPanel 
                  << mainOrganizer.Break
                  << topTelemetryPanel 
                  << mainOrganizer.Break
                  << bottomContentPanel;
}

void Application::buildNavBar() {
   navBarTitleLabel.SetText("SmartDrive");
    navBarTitleLabel.SetHeight(100_perc); 
    navBarTitleLabel.SetWidth(20_perc); 
    
    navBarLeftSpacer.SetHeight(1_u);
    navBarLeftSpacer.SetWidth(10_perc);

    btnDashboard.Text = "Dashboard"; 
    btnAINav.Text     = "AI Navigation";  
    btnModules.Text   = "Modules";        
    btnSettings.Text  = "Settings";

    btnDashboard.SetWidth(12_perc); btnDashboard.SetHeight(70_perc);
    btnAINav.SetWidth(12_perc);     btnAINav.SetHeight(70_perc);
    btnModules.SetWidth(12_perc);   btnModules.SetHeight(70_perc);
    btnSettings.SetWidth(12_perc);  btnSettings.SetHeight(70_perc);

    navBarDisplay.SetHeight(100_perc);
    navBarDisplay.SetWidth(12_perc); 
    navBarDisplay.GetLayer().Add(navBarLayer);

    
    topNavBarOrganizer << navBarTitleLabel 
                       << navBarLeftSpacer
                       << btnDashboard <<  btnAINav << btnModules << btnSettings 
                       << navBarDisplay;

    profilePic.Import("profile.png"); 
    profilePic.Prepare(); 
    updateNavBarGraphics();
}


void Application::updateNavBarGraphics() {
    navBarLayer.Clear();
    if (profilePic.HasData()) {
        // Use mainPanel to safely get a primitive integer for the screen width!
        int rightAlignX = mainPanel.GetInteriorSize().Width - 60; 
        profilePic.Draw(navBarLayer, rightAlignX, 5); 
    }
}

void Application::buildTelemetry() {
    // Spacer pushes the telemetry text towards the center
    telemetrySpacer.SetWidth(15_u); 
    telemetrySpacer.SetHeight(1_u);

    // Bolder, slightly larger labels
    lblSpeed.SetText("SPEED: 0 km/h   ");
    lblBattery.SetText("|   BATT: 95%   ");
    lblIMU.SetText("|   IMU: 45.0   ");
    lblGPS.SetText("|   GPS: 35.1503");

    // Making the widgets taller often scales the text up in Gorgon
    lblSpeed.SetHeight(4_u);
    lblBattery.SetHeight(4_u);
    lblIMU.SetHeight(4_u);
    lblGPS.SetHeight(4_u);
    
    topTelemetryOrganizer << telemetrySpacer << lblSpeed << lblBattery << lblIMU << lblGPS;
}

void Application::buildHUD() {
    // 1. Full Screen Camera Background
    cameraFeed.SetWidth(100_perc);
    cameraFeed.SetHeight(100_perc);
    cameraFeed.GetLayer().Add(cameraLayer);
    bottomContentPanel.Add(cameraFeed); 

    // 2. Setup HUD Overlay (for Sliders)
    hudOverlayDisplay.SetWidth(100_perc);
    hudOverlayDisplay.SetHeight(100_perc);
    hudOverlayDisplay.GetLayer().Add(hudOverlayLayer);
    bottomContentPanel.Add(hudOverlayDisplay); 
    updateHUDGraphics();

    // 3. Right Thumb Gear Buttons
    btnGearP.Text = "P"; btnGearR.Text = "R"; btnGearN.Text = "N"; btnGearD.Text = "D";
    btnGearP.SetWidth(3_u); btnGearP.SetHeight(3_u);
    btnGearR.SetWidth(3_u); btnGearR.SetHeight(3_u);
    btnGearN.SetWidth(3_u); btnGearN.SetHeight(3_u);
    btnGearD.SetWidth(3_u); btnGearD.SetHeight(3_u);

    // 4. Center Bottom Action Buttons
    btnPickUp.Text = "Pick Up"; 
    btnLights.Text = "Lights"; 
    btnEmergencyStop.Text = "E-STOP";
    
    btnPickUp.SetWidth(8_u); btnPickUp.SetHeight(3_u);
    btnLights.SetWidth(8_u); btnLights.SetHeight(3_u);
    btnEmergencyStop.SetWidth(8_u); btnEmergencyStop.SetHeight(3_u);

    // We rely on the ResizedEvent to move these exactly into place!
    bottomContentPanel.Add(btnGearP); bottomContentPanel.Add(btnGearR);
    bottomContentPanel.Add(btnGearN); bottomContentPanel.Add(btnGearD);
    bottomContentPanel.Add(btnPickUp); bottomContentPanel.Add(btnLights);
    bottomContentPanel.Add(btnEmergencyStop);
    
}

void Application::updateHUDGraphics() {
    hudOverlayLayer.Clear();
    Gorgon::Graphics::RGBAf hudColor(0.2f, 0.2f, 0.2f, 0.6f); 

    int canvasWidth = mainPanel.GetInteriorSize().Width;
    int canvasHeight = bottomContentPanel.GetInteriorSize().Height;
    
    if (canvasHeight < 50) canvasHeight = mainPanel.GetInteriorSize().Height - 150; 

    auto steeringTrack = Gorgon::Graphics::BlankImage({60, 200}, hudColor);
    steeringTrack.Draw(hudOverlayLayer, 40, (canvasHeight / 2) - 100);

    auto throttleTrack = Gorgon::Graphics::BlankImage({60, 260}, hudColor);
    throttleTrack.Draw(hudOverlayLayer, canvasWidth - 160, 40);
}
bool Application::Quit() {
    return true;
}