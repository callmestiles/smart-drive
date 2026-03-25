#include "Application.h"
#include <Gorgon/Graphics/BlankImage.h>
#include <iostream>
#include <cmath> 

Application::Application(UI::Window &window) : window(window) {

    window.Add(mainPanel);
    mainPanel.SetWidth(100_perc);
    mainPanel.SetHeight(100_perc);
    mainPanel.AttachOrganizer(mainOrganizer);
    
    buildMainContent();

    // ── LOAD GRAPHICS ASSETS ──
    profilePic.Import("profile.png"); 
    profilePic.Prepare(); 
    
    joyBaseTx.Import("mobile-controls-1/joystick_circle_pad_a.png"); 
    joyBaseTx.Prepare();
    
    joyKnobTx.Import("mobile-controls-1/button_circle.png"); 
    joyKnobTx.Prepare();

    // ── VIEW TOGGLE EVENT ──
    btnToggleView.ClickEvent.Register([this]() {
        this->is3DViewActive = !this->is3DViewActive;
        this->cameraLayer.Clear();
        this->modelLayer.Clear();

        if (this->is3DViewActive) {
            this->btnToggleView.Text = "VIEW: CAM";
            Gorgon::Graphics::RGBAf modelBgColor(0.1f, 0.2f, 0.3f, 1.0f); 
            auto placeholder3D = Gorgon::Graphics::BlankImage({853, 500}, modelBgColor);
            placeholder3D.Draw(this->modelLayer, 690, 0);
            std::cout << "Switched to 3D Model View\n";
        } else {
            this->btnToggleView.Text = "VIEW: 3D";
            std::cout << "Switched to Camera Feed\n";
        }
    });

    // ── CONTROL MODE TOGGLE EVENT ──
    btnToggleMode.ClickEvent.Register([this]() {
        this->isJoystickMode = !this->isJoystickMode;
        this->applyControlMode();
        std::cout << "Control Mode Switched!\n";
    });

   // ── GLOBAL MOUSE TRACKING FOR JOYSTICKS ──
    window.Add(mouseInputLayer);

    mouseInputLayer.SetClick([this](auto& layer, auto pos, auto btn) {
        if (!this->isJoystickMode) return;

        std::cout << "---- MOUSE CLICK DETECTED! ---- X: " << pos.X << " Y: " << pos.Y << "\n";

        int halfScreen = this->mainPanel.GetInteriorSize().Width / 2;
        if (pos.X < halfScreen) {
            this->isLeftDragging = true;
            std::cout << "-> Left Joystick GRABBED!\n";
        } else {
            this->isRightDragging = true;
            std::cout << "-> Right Joystick GRABBED!\n";
        }
    });

    mouseInputLayer.SetMove([this](auto& layer, auto pos) {
        if (!this->isJoystickMode) return;

        int winW = this->mainPanel.GetInteriorSize().Width;
        int winH = this->mainPanel.GetInteriorSize().Height;
        if (winW == 0 || winH == 0) return;

        int leftCenterX = (winW * 15) / 100;
        int rightCenterX = (winW * 85) / 100;
        int centerY = (winH * 50) / 100; // <--- MAKE SURE THIS MATCHES THE HEIGHT YOU CHOSE

        // -- LEFT JOYSTICK MATH --
        if (this->isLeftDragging) {
            float dx = pos.X - leftCenterX;
            float dy = pos.Y - centerY; 
            
            std::cout << "-> MOVING LEFT JOYSTICK! dx: " << dx << " dy: " << dy << "\n";

            float distance = std::sqrt((dx * dx) + (dy * dy));
            int maxRadius = 50; // Change to 60 later when you resize the images
            if (distance > maxRadius) {
                dx = (dx / distance) * maxRadius;
                dy = (dy / distance) * maxRadius;
            }

            this->drawJoystick(this->leftJoyLayer, leftCenterX, centerY, dx, dy);
        }

        // -- RIGHT JOYSTICK MATH --
        if (this->isRightDragging) {
            float dx = pos.X - rightCenterX;
            float dy = pos.Y - centerY; 
            float distance = std::sqrt((dx * dx) + (dy * dy));

            int maxRadius = 50; // Change to 60 later when you resize the images
            if (distance > maxRadius) {
                dx = (dx / distance) * maxRadius;
                dy = (dy / distance) * maxRadius;
            }

            this->drawJoystick(this->rightJoyLayer, rightCenterX, centerY, dx, dy);
        }
    });

    mouseInputLayer.SetDown([this](auto& layer, auto pos, auto btn) {
        std::cout << "---- MOUSE DOWN DETECTED! ---- X: " << pos.X << " Y: " << pos.Y << "\n";

        int winW = this->mainPanel.GetInteriorSize().Width;
        int winH = this->mainPanel.GetInteriorSize().Height;
        if (winW == 0 || winH == 0) return;

        int leftCenterX = (winW * 15) / 100;
        int rightCenterX = (winW * 85) / 100;
        int centerY = (winH * 50) / 100; // <--- MAKE SURE THIS MATCHES THE HEIGHT YOU CHOSE

        if (this->isLeftDragging) {
            this->isLeftDragging = false;
            this->drawJoystick(this->leftJoyLayer, leftCenterX, centerY, 0, 0); 
        }
        if (this->isRightDragging) {
            this->isRightDragging = false;
            this->drawJoystick(this->rightJoyLayer, rightCenterX, centerY, 0, 0); 
        }
    });

    window.ResizedEvent.Register([this] {
        // BUG FIX: Do NOT override mainPanel.SetWidth() with raw integers!
        // It is already initialized to 100_perc in the constructor. It will resize itself!
        updateNavBarGraphics();
        
        // This ensures the joysticks/D-pads cleanly snap to their new % positions
        applyControlMode();
    });
}

void Application::buildMainContent() {
    topNavBarPanel.SetWidth(100_perc); topNavBarPanel.SetHeight(12_perc); 
    topNavBarPanel.AttachOrganizer(topNavBarOrganizer);
    buildNavBar();

    topTelemetryPanel.SetWidth(100_perc); topTelemetryPanel.SetHeight(13_perc); 
    topTelemetryPanel.AttachOrganizer(topTelemetryOrganizer);
    buildTelemetry();
    
    bottomContentPanel.SetWidth(100_perc); bottomContentPanel.SetHeight(75_perc);
    buildHUD(); 
    
    mainOrganizer << topNavBarPanel << mainOrganizer.Break << topTelemetryPanel << mainOrganizer.Break << bottomContentPanel;
}

void Application::buildNavBar() {
    navBarTitleLabel.SetText("SmartDrive"); navBarTitleLabel.SetHeight(100_perc); navBarTitleLabel.SetWidth(20_perc); 
    navBarLeftSpacer.SetHeight(1_u); navBarLeftSpacer.SetWidth(10_perc);

    btnDashboard.Text = "Dashboard"; btnAINav.Text = "AI Navigation";  
    btnModules.Text   = "Modules";   btnSettings.Text = "Settings";

    btnDashboard.SetWidth(12_perc); btnDashboard.SetHeight(70_perc);
    btnAINav.SetWidth(12_perc);     btnAINav.SetHeight(70_perc);
    btnModules.SetWidth(12_perc);   btnModules.SetHeight(70_perc);
    btnSettings.SetWidth(12_perc);  btnSettings.SetHeight(70_perc);

    navBarDisplay.SetHeight(100_perc); navBarDisplay.SetWidth(12_perc); 
    navBarDisplay.GetLayer().Add(navBarLayer);
    
    topNavBarOrganizer << navBarTitleLabel << navBarLeftSpacer << btnDashboard <<  btnAINav << btnModules << btnSettings << navBarDisplay;
}

void Application::updateNavBarGraphics() {
    navBarLayer.Clear();
    if (profilePic.HasData()) {
        int rightAlignX = mainPanel.GetInteriorSize().Width - 60; 
        profilePic.Draw(navBarLayer, rightAlignX, 5); 
    }
}

void Application::buildTelemetry() {
    telemetrySpacer.SetWidth(15_u); telemetrySpacer.SetHeight(1_u);

    lblSpeed.SetText("SPEED: 0 km/h   "); lblBattery.SetText("|   BATT: 95%   ");
    lblIMU.SetText("|   IMU: 45.0   ");     lblGPS.SetText("|   GPS: 35.1503");

    lblSpeed.SetHeight(4_u); lblBattery.SetHeight(4_u); lblIMU.SetHeight(4_u); lblGPS.SetHeight(4_u);
    
    topTelemetryOrganizer << telemetrySpacer << lblSpeed << lblBattery << lblIMU << lblGPS;
}

void Application::buildHUD() {
    cameraFeed.SetWidth(100_perc); cameraFeed.SetHeight(100_perc);
    cameraFeed.GetLayer().Add(cameraLayer); 
    cameraFeed.GetLayer().Add(modelLayer); 
    
    cameraFeed.GetLayer().Add(leftJoyLayer);
    cameraFeed.GetLayer().Add(rightJoyLayer);

    bottomContentPanel.Add(cameraFeed); 

    lblMoveControl.SetText("Movement Control"); lblMoveControl.SetWidth(15_u); lblMoveControl.SetHeight(3_u);
    lblArmControl.SetText("Arm Control");       lblArmControl.SetWidth(15_u);  lblArmControl.SetHeight(3_u);
    
    bottomContentPanel.Add(lblMoveControl);
    bottomContentPanel.Add(lblArmControl);

    // 16 D-Pad Buttons setup
    btnMoveUpFine.Text = "^"; btnMoveUpCoarse.Text = "^^";
    btnMoveDownFine.Text = "v"; btnMoveDownCoarse.Text = "vv";
    btnMoveLeftFine.Text = "<"; btnMoveLeftCoarse.Text = "<<";
    btnMoveRightFine.Text = ">"; btnMoveRightCoarse.Text = ">>";

    btnArmUpFine.Text = "^"; btnArmUpCoarse.Text = "^^";
    btnArmDownFine.Text = "v"; btnArmDownCoarse.Text = "vv";
    btnArmLeftFine.Text = "<"; btnArmLeftCoarse.Text = "<<";
    btnArmRightFine.Text = ">"; btnArmRightCoarse.Text = ">>";

    // RESTORED: Your original Dimension metrics layout
    auto ds = 4_u; 
    btnMoveUpFine.SetWidth(ds); btnMoveUpFine.SetHeight(ds); btnMoveUpCoarse.SetWidth(ds); btnMoveUpCoarse.SetHeight(ds);
    btnMoveDownFine.SetWidth(ds); btnMoveDownFine.SetHeight(ds); btnMoveDownCoarse.SetWidth(ds); btnMoveDownCoarse.SetHeight(ds);
    btnMoveLeftFine.SetWidth(ds); btnMoveLeftFine.SetHeight(ds); btnMoveLeftCoarse.SetWidth(ds); btnMoveLeftCoarse.SetHeight(ds);
    btnMoveRightFine.SetWidth(ds); btnMoveRightFine.SetHeight(ds); btnMoveRightCoarse.SetWidth(ds); btnMoveRightCoarse.SetHeight(ds);

    btnArmUpFine.SetWidth(ds); btnArmUpFine.SetHeight(ds); btnArmUpCoarse.SetWidth(ds); btnArmUpCoarse.SetHeight(ds);
    btnArmDownFine.SetWidth(ds); btnArmDownFine.SetHeight(ds); btnArmDownCoarse.SetWidth(ds); btnArmDownCoarse.SetHeight(ds);
    btnArmLeftFine.SetWidth(ds); btnArmLeftFine.SetHeight(ds); btnArmLeftCoarse.SetWidth(ds); btnArmLeftCoarse.SetHeight(ds);
    btnArmRightFine.SetWidth(ds); btnArmRightFine.SetHeight(ds); btnArmRightCoarse.SetWidth(ds); btnArmRightCoarse.SetHeight(ds);

    bottomContentPanel.Add(btnMoveUpFine); bottomContentPanel.Add(btnMoveUpCoarse);
    bottomContentPanel.Add(btnMoveDownFine); bottomContentPanel.Add(btnMoveDownCoarse);
    bottomContentPanel.Add(btnMoveLeftFine); bottomContentPanel.Add(btnMoveLeftCoarse);
    bottomContentPanel.Add(btnMoveRightFine); bottomContentPanel.Add(btnMoveRightCoarse);
    
    bottomContentPanel.Add(btnArmUpFine); bottomContentPanel.Add(btnArmUpCoarse);
    bottomContentPanel.Add(btnArmDownFine); bottomContentPanel.Add(btnArmDownCoarse);
    bottomContentPanel.Add(btnArmLeftFine); bottomContentPanel.Add(btnArmLeftCoarse);
    bottomContentPanel.Add(btnArmRightFine); bottomContentPanel.Add(btnArmRightCoarse);

    // Bottom Row Action Buttons
    btnBoost.Text = "BOOST"; btnEStop.Text = "E-STOP"; btnLights.Text = "LIGHTS";
    btnToggleView.Text = "VIEW: 3D"; btnToggleMode.Text = "MODE: D-PAD";

    auto bw = 12_perc, bh = 4_u;
    btnBoost.SetWidth(bw); btnBoost.SetHeight(bh); btnEStop.SetWidth(bw); btnEStop.SetHeight(bh);
    btnLights.SetWidth(bw); btnLights.SetHeight(bh); btnToggleView.SetWidth(bw); btnToggleView.SetHeight(bh);
    btnToggleMode.SetWidth(bw); btnToggleMode.SetHeight(bh);

    bottomContentPanel.Add(btnBoost); bottomContentPanel.Add(btnEStop); bottomContentPanel.Add(btnLights);
    bottomContentPanel.Add(btnToggleView); bottomContentPanel.Add(btnToggleMode);

    btnBoost.Move(12_perc, 82_perc);
    btnEStop.Move(28_perc, 82_perc);
    btnLights.Move(44_perc, 82_perc);
    btnToggleView.Move(60_perc, 82_perc);
    btnToggleMode.Move(76_perc, 82_perc);

    lblMoveControl.Move(6_perc, 30_perc);
    lblArmControl.Move(75_perc, 30_perc);

    applyControlMode(); 
}

void Application::applyControlMode() {
    if (isJoystickMode) {
        btnToggleMode.Text = "MODE: JOY";
        
        // Hide D-Pads off screen (Using safe _perc dimensions!)
        btnMoveUpFine.Move(-1000, -1000); btnMoveUpCoarse.Move(-1000, -1000);
        btnMoveDownFine.Move(-1000, -1000); btnMoveDownCoarse.Move(-1000, -1000);
        btnMoveLeftFine.Move(-1000, -1000); btnMoveLeftCoarse.Move(-1000, -1000);
        btnMoveRightFine.Move(-1000, -1000); btnMoveRightCoarse.Move(-1000, -1000);
        
        btnArmUpFine.Move(-1000, -1000); btnArmUpCoarse.Move(-1000, -1000);
        btnArmDownFine.Move(-1000, -1000); btnArmDownCoarse.Move(-1000, -1000);
        btnArmLeftFine.Move(-1000, -1000); btnArmLeftCoarse.Move(-1000, -1000);
        btnArmRightFine.Move(-1000, -1000); btnArmRightCoarse.Move(-1000, -1000);
        // Dynamically plot joysticks on screen
        int winW = this->mainPanel.GetInteriorSize().Width;
        int winH = this->mainPanel.GetInteriorSize().Height;

        int leftCenterX = (winW * 15) / 100;
        int rightCenterX = (winW * 85) / 100;
        int centerY = (winH * 45) / 100;

        drawJoystick(leftJoyLayer, leftCenterX, centerY, 0, 0);
        drawJoystick(rightJoyLayer, rightCenterX, centerY, 0, 0);

    } else {
        btnToggleMode.Text = "MODE: D-PAD";
        
        leftJoyLayer.Clear();
        rightJoyLayer.Clear();

        // RESTORED: Show D-Pads at your original anchor percentages
        btnMoveUpFine.Move(13_perc, 36_perc);     btnMoveUpCoarse.Move(13_perc, 28_perc);
        btnMoveDownFine.Move(13_perc, 52_perc);   btnMoveDownCoarse.Move(13_perc, 60_perc);
        btnMoveLeftFine.Move(9_perc, 44_perc);    btnMoveLeftCoarse.Move(5_perc, 44_perc);
        btnMoveRightFine.Move(17_perc, 44_perc);  btnMoveRightCoarse.Move(21_perc, 44_perc);

        btnArmUpFine.Move(81_perc, 36_perc);      btnArmUpCoarse.Move(81_perc, 28_perc);
        btnArmDownFine.Move(81_perc, 52_perc);    btnArmDownCoarse.Move(81_perc, 60_perc);
        btnArmLeftFine.Move(77_perc, 44_perc);    btnArmLeftCoarse.Move(73_perc, 44_perc);
        btnArmRightFine.Move(85_perc, 44_perc);   btnArmRightCoarse.Move(89_perc, 44_perc);
    }
}

void Application::drawJoystick(Gorgon::Graphics::Layer& layer, int centerX, int centerY, float knobOffsetX, float knobOffsetY) {
    layer.Clear();
    
    if (joyBaseTx.HasData()) {
        int baseWidth = 180;
        int baseHeight = 180;
        joyBaseTx.Draw(layer, centerX - (baseWidth / 2), centerY - (baseHeight / 2)); 
    }
    
    if (joyKnobTx.HasData()) {
        int knobWidth = 60;  
        int knobHeight = 60; 
        joyKnobTx.Draw(layer, 
                       centerX - (knobWidth / 2) + static_cast<int>(knobOffsetX), 
                       centerY - (knobHeight / 2) + static_cast<int>(knobOffsetY));
    }
}

bool Application::Quit() {
    return true;
}