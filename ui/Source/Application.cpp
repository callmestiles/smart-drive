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
        int winW = this->window.GetInteriorSize().Width;
        int winH = this->window.GetInteriorSize().Height;

        mainPanel.SetWidth(winW);
        mainPanel.SetHeight(winH);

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
        int rightAlignX = mainPanel.GetInteriorSize().Width - 60; 
        profilePic.Draw(navBarLayer, rightAlignX, 5); 
    }
}

void Application::buildTelemetry() {
    telemetrySpacer.SetWidth(15_u); 
    telemetrySpacer.SetHeight(1_u);

    lblSpeed.SetText("SPEED: 0 km/h   ");
    lblBattery.SetText("|   BATT: 95%   ");
    lblIMU.SetText("|   IMU: 45.0   ");
    lblGPS.SetText("|   GPS: 35.1503");

    lblSpeed.SetHeight(4_u);
    lblBattery.SetHeight(4_u);
    lblIMU.SetHeight(4_u);
    lblGPS.SetHeight(4_u);
    
    topTelemetryOrganizer << telemetrySpacer << lblSpeed << lblBattery << lblIMU << lblGPS;
}

void Application::buildHUD() {
    // 1. Full Screen Camera Background
    // cameraFeed.SetWidth(100_perc);
    // cameraFeed.SetHeight(100_perc);
    // cameraFeed.GetLayer().Add(cameraLayer);
    // bottomContentPanel.Add(cameraFeed); 

    // 2. Setup Labels
    lblMoveControl.SetText("Movement Control");
    lblArmControl.SetText("Arm Control");

    // Give labels enough width/height so the text doesn't crop!
    lblMoveControl.SetWidth(15_u); lblMoveControl.SetHeight(3_u);
    lblArmControl.SetWidth(15_u);  lblArmControl.SetHeight(3_u);

    // 3. Setup D-Pad Buttons
    btnMoveUp.Text = "^"; btnMoveDown.Text = "v"; 
    btnMoveLeft.Text = "<"; btnMoveRight.Text = ">";
    
    btnArmUp.Text = "^"; btnArmDown.Text = "v"; 
    btnArmLeft.Text = "<"; btnArmRight.Text = ">";

    // 4. Square buttons
    btnMoveUp.SetWidth(4_u); btnMoveUp.SetHeight(4_u);
    btnMoveDown.SetWidth(4_u); btnMoveDown.SetHeight(4_u);
    btnMoveLeft.SetWidth(4_u); btnMoveLeft.SetHeight(4_u);
    btnMoveRight.SetWidth(4_u); btnMoveRight.SetHeight(4_u);

    btnArmUp.SetWidth(4_u); btnArmUp.SetHeight(4_u);
    btnArmDown.SetWidth(4_u); btnArmDown.SetHeight(4_u);
    btnArmLeft.SetWidth(4_u); btnArmLeft.SetHeight(4_u);
    btnArmRight.SetWidth(4_u); btnArmRight.SetHeight(4_u);

    // 5. Add EVERYTHING to the bottom panel AFTER the camera
    bottomContentPanel.Add(lblMoveControl);
    bottomContentPanel.Add(btnMoveUp); bottomContentPanel.Add(btnMoveDown); 
    bottomContentPanel.Add(btnMoveLeft); bottomContentPanel.Add(btnMoveRight);

    bottomContentPanel.Add(lblArmControl);
    bottomContentPanel.Add(btnArmUp); bottomContentPanel.Add(btnArmDown); 
    bottomContentPanel.Add(btnArmLeft); bottomContentPanel.Add(btnArmRight);
    
   lblMoveControl.Move(9_perc, 31_perc);
    btnMoveUp.Move(9_perc, 42_perc);
    btnMoveDown.Move(9_perc, 81_perc);
    btnMoveLeft.Move(2_perc, 60_perc);
    btnMoveRight.Move(16_perc, 60_perc);

    // Right D-Pad (Anchored around X = 80%, Y = 40%)
    lblArmControl.Move(86_perc, 31_perc);
    btnArmUp.Move(85_perc, 42_perc);
    btnArmDown.Move(85_perc, 81_perc);
    btnArmLeft.Move(78_perc, 60_perc);
    btnArmRight.Move(92_perc, 60_perc);
}

bool Application::Quit() {
    return true;
}