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
        mainPanel.SetHeight(this->window.GetInteriorSize().Height);
        mainPanel.SetWidth(this->window.GetInteriorSize().Width);
        
        bottomContentPanel.SetHeight(mainPanel.GetInteriorSize().Height - 14); // Adjust for top bars
        navBarDisplay.SetWidth(topNavBarPanel.GetInteriorSize().Width - 650); // Leave room for new nav buttons
        
        updateNavBarGraphics();

        // ── DYNAMIC HUD POSITIONING ──
        int canvasWidth = bottomContentPanel.GetInteriorSize().Width;
        int canvasHeight = bottomContentPanel.GetInteriorSize().Height;
        
        // Gears pinned perfectly to the right edge for the right thumb
        int rightEdgeX = canvasWidth - 80;
        btnGearP.Move(rightEdgeX, 40);
        btnGearR.Move(rightEdgeX, 120);
        btnGearN.Move(rightEdgeX, 200);
        btnGearD.Move(canvasWidth - 80, 280);

        // Action Buttons clustered in the bottom-center!
        int centerX = (canvasWidth / 2) - 150; // Center offset
        btnPickUp.Move(centerX, canvasHeight - 60);
        btnLights.Move(centerX + 110, canvasHeight - 60);
        btnEmergencyStop.Move(centerX + 220, canvasHeight - 60);

        updateHUDGraphics();
    });
}

void Application::buildMainContent() {
    // 1. Beefy NavBar for easy tapping
    topNavBarPanel.SetWidth(100_perc);
    topNavBarPanel.SetHeight(6_u); // Made taller for fingers
    topNavBarPanel.AttachOrganizer(topNavBarOrganizer);
    buildNavBar();

    // 2. Telemetry Section
    topTelemetryPanel.SetWidth(100_perc);
    topTelemetryPanel.SetHeight(8_u); 
    topTelemetryPanel.AttachOrganizer(topTelemetryOrganizer);
    buildTelemetry();
    
    // 3. The HUD / Camera Canvas
    bottomContentPanel.SetWidth(100_perc);
    bottomContentPanel.SetHeight(mainPanel.GetInteriorSize().Height - 14);
    buildHUD(); 
    
    mainOrganizer << topNavBarPanel 
                  << mainOrganizer.Break
                  << topTelemetryPanel 
                  << mainOrganizer.Break
                  << bottomContentPanel;
}

void Application::buildNavBar() {
    navBarTitleLabel.SetText("SmartDrive");
    navBarTitleLabel.SetHeight(5_u); 
    
    btnDashboard.Text = "Dashboard"; 
    btnAINav.Text     = "AI Navigation";  
    btnModules.Text   = "Modules";        
    btnSettings.Text  = "Settings";

    btnDashboard.SetWidth(8.5_u); btnDashboard.SetHeight(2.5_u);
    btnAINav.SetWidth(8.5_u);     btnAINav.SetHeight(2.5_u);
    btnModules.SetWidth(8.5_u);   btnModules.SetHeight(2.5_u);
    btnSettings.SetWidth(8.5_u);  btnSettings.SetHeight(2.5_u);
    
    navBarLeftSpacer.SetWidth(15_perc); 
    navBarLeftSpacer.SetHeight(1_u);
    
    navBarDisplay.SetHeight(100_perc);
    navBarDisplay.GetLayer().Add(navBarLayer);
    
    topNavBarOrganizer << navBarTitleLabel 
                       << navBarLeftSpacer
                       << btnDashboard << btnAINav << btnModules << btnSettings 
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

    int canvasWidth = bottomContentPanel.GetInteriorSize().Width;
    int canvasHeight = bottomContentPanel.GetInteriorSize().Height;

    // LEFT THUMB: Steering Track (Pinned to the middle-left edge)
    auto steeringTrack = Gorgon::Graphics::BlankImage({60, 200}, hudColor);
    steeringTrack.Draw(hudOverlayLayer, 40, (canvasHeight / 2) - 100);

    // RIGHT THUMB: Throttle Track (Pinned to the right, next to gears)
    auto throttleTrack = Gorgon::Graphics::BlankImage({60, 260}, hudColor);
    throttleTrack.Draw(hudOverlayLayer, canvasWidth - 160, 40);
}

bool Application::Quit() {
    return true;
}