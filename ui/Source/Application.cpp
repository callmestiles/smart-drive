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
        // Keep main panels stretched
        sidebarPanel.SetHeight(this->window.GetInteriorSize().Height);
        mainPanel.SetHeight(this->window.GetInteriorSize().Height);
        mainPanel.SetWidth(this->window.GetInteriorSize().Width - mainPanel.GetCurrentLocation().X);
        
        // Stretch the bare bottom content panel
        bottomContentPanel.SetHeight(mainPanel.GetInteriorSize().Height - bottomContentPanel.GetCurrentLocation().Y);
        
        // Update NavBar profile pic positioning
        navBarDisplay.SetWidth(topNavBarPanel.GetInteriorSize().Width - 250); 
        updateNavBarGraphics();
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
    
    // Stack the three sections: NavBar, Telemetry, and the bare Bottom Panel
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

bool Application::Quit() {
    return true;
}