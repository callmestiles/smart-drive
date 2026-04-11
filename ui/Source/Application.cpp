// THIS MUST BE DEFINED EXACTLY ONCE BEFORE INCLUDING THE HEADER
#define TINYOBJLOADER_IMPLEMENTATION
#include "tiny_obj_loader.h"

#include "Application.h"
#include <Gorgon/Graphics/BlankImage.h>
#include <iostream>
#include <cmath> 
#include <cstring> // For memcpy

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

    // 1. GRAB JOYSTICK
    mouseInputLayer.SetDown([this](auto& layer, auto pos, auto btn) {
        if (!this->isJoystickMode) return;
        
        int winW = this->mainPanel.GetInteriorSize().Width;
        int winH = this->mainPanel.GetInteriorSize().Height;
        if (winW == 0 || winH == 0) return;

        int leftCenterX = (winW * 15) / 100;
        int rightCenterX = (winW * 85) / 100;
        int centerY = (winH * 45) / 100; 

        float leftDx = pos.X - leftCenterX;
        float leftDy = pos.Y - centerY;
        if (std::sqrt((leftDx * leftDx) + (leftDy * leftDy)) <= 90.0f) {
            this->isLeftDragging = true;
            std::cout << "-> Left Joystick GRABBED!\n";
        }

        float rightDx = pos.X - rightCenterX;
        float rightDy = pos.Y - centerY;
        if (std::sqrt((rightDx * rightDx) + (rightDy * rightDy)) <= 90.0f) {
            this->isRightDragging = true;
            std::cout << "-> Right Joystick GRABBED!\n";
        }
    });

    // 2. DRAG JOYSTICK
    mouseInputLayer.SetMove([this](auto& layer, auto pos) {
        if (!this->isJoystickMode) return;

        int winW = this->mainPanel.GetInteriorSize().Width;
        int winH = this->mainPanel.GetInteriorSize().Height;
        if (winW == 0 || winH == 0) return;

        int leftCenterX = (winW * 15) / 100;
        int rightCenterX = (winW * 85) / 100;
        int centerY = (winH * 45) / 100; 

        if (this->isLeftDragging) {
            float dx = pos.X - leftCenterX;
            float dy = pos.Y - centerY; 
                         
            float distance = std::sqrt((dx * dx) + (dy * dy));
            int maxRadius = 60; 
            if (distance > maxRadius) {
                dx = (dx / distance) * maxRadius;
                dy = (dy / distance) * maxRadius;
            }
            this->drawJoystick(this->leftJoyLayer, leftCenterX, centerY, dx, dy);
        }

        if (this->isRightDragging) {
            float dx = pos.X - rightCenterX;
            float dy = pos.Y - centerY; 
            
            float distance = std::sqrt((dx * dx) + (dy * dy));
            int maxRadius = 60; 
            if (distance > maxRadius) {
                dx = (dx / distance) * maxRadius;
                dy = (dy / distance) * maxRadius;
            }
            this->drawJoystick(this->rightJoyLayer, rightCenterX, centerY, dx, dy);
        }
    });

    // 3. RELEASE JOYSTICK
    mouseInputLayer.SetUp([this](auto& layer, auto pos, auto btn) {
        int winW = this->mainPanel.GetInteriorSize().Width;
        int winH = this->mainPanel.GetInteriorSize().Height;
        if (winW == 0 || winH == 0) return;

        int leftCenterX = (winW * 15) / 100;
        int rightCenterX = (winW * 85) / 100;
        int centerY = (winH * 45) / 100; 

        if (this->isLeftDragging) {
            this->isLeftDragging = false;
            this->drawJoystick(this->leftJoyLayer, leftCenterX, centerY, 0, 0); 
            std::cout << "---- MOUSE UP DETECTED! Releasing Left ----\n";
        }
        if (this->isRightDragging) {
            this->isRightDragging = false;
            this->drawJoystick(this->rightJoyLayer, rightCenterX, centerY, 0, 0); 
            std::cout << "---- MOUSE UP DETECTED! Releasing Right ----\n";
        }
    });

    window.ResizedEvent.Register([this] {
        updateNavBarGraphics();
        applyControlMode();
    });

    // NOTE: Init3D() is purposely removed from here! We use lazy initialization now.
}

void Application::Init3D() {
    // Save Gorgon's current FBO state just in case
    int previousFBO;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previousFBO);

    // 1. SETUP OFFLINE FRAMEBUFFER (FBO)
    glGenFramebuffers(1, &fbo3D);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo3D);

    glGenTextures(1, &colorTex3D);
    glBindTexture(GL_TEXTURE_2D, colorTex3D);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, renderW, renderH, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTex3D, 0);

    glGenRenderbuffers(1, &depthRb3D);
    glBindRenderbuffer(GL_RENDERBUFFER, depthRb3D);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, renderW, renderH);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depthRb3D);

    if(glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::cout << "CRITICAL ERROR: FBO is not complete! fbo3D = " << fbo3D << "\n";
    }

    glBindFramebuffer(GL_FRAMEBUFFER, previousFBO);

    // 2. COMPILE GLSL SHADERS
    const char* vertexShaderSource = R"(
        #version 330 core
        layout (location = 0) in vec3 aPos;
        layout (location = 1) in vec3 aNormal;
        uniform float u_angle;
        out vec3 vNormal;
        void main() {
            // Spin the model
            float c = cos(u_angle);
            float s = sin(u_angle);
            mat4 rot = mat4(
                c, 0.0, -s, 0.0,
                0.0, 1.0, 0.0, 0.0,
                s, 0.0, c, 0.0,
                0.0, 0.0, 0.0, 1.0
            );
            
            // Because we now auto-scale on the CPU, we don't need wild math here!
            // Just apply the rotation and push the Z slightly back.
            vec4 pos = rot * vec4(aPos, 1.0); 
            gl_Position = vec4(pos.x, pos.y, pos.z * 0.1, 1.0);
            vNormal = mat3(rot) * aNormal;
        }
    )";

    const char* fragmentShaderSource = R"(
        #version 330 core
        in vec3 vNormal;
        out vec4 FragColor;
        void main() {
            vec3 norm = normalize(vNormal);
            // Basic directional lighting from the top-right
            vec3 lightDir = normalize(vec3(0.5, 1.0, 0.5)); 
            float diff = max(dot(norm, lightDir), 0.3); 
            
            vec3 objectColor = vec3(0.2, 0.7, 0.9); // Bright Cyan Car
            FragColor = vec4(objectColor * diff, 1.0);
        }
    )";

    unsigned int vertexShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertexShader, 1, &vertexShaderSource, NULL);
    glCompileShader(vertexShader);

    unsigned int fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragmentShader, 1, &fragmentShaderSource, NULL);
    glCompileShader(fragmentShader);

    shaderProgram3D = glCreateProgram();
    glAttachShader(shaderProgram3D, vertexShader);
    glAttachShader(shaderProgram3D, fragmentShader);
    glLinkProgram(shaderProgram3D);
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    // 3. LOAD 3D MODEL (.OBJ)
    tinyobj::attrib_t attrib;
    std::vector<tinyobj::shape_t> shapes;
    std::vector<tinyobj::material_t> materials;
    std::string warn, err;

    // Check your console to ensure this actually returns TRUE!
    bool ret = tinyobj::LoadObj(&attrib, &shapes, &materials, &warn, &err, "car.obj");

    std::vector<float> vertices;
    if (ret) {
        for (const auto& shape : shapes) {
            for (const auto& index : shape.mesh.indices) {
                vertices.push_back(attrib.vertices[3 * index.vertex_index + 0]);
                vertices.push_back(attrib.vertices[3 * index.vertex_index + 1]);
                vertices.push_back(attrib.vertices[3 * index.vertex_index + 2]);
                
                if (index.normal_index >= 0) {
                    vertices.push_back(attrib.normals[3 * index.normal_index + 0]);
                    vertices.push_back(attrib.normals[3 * index.normal_index + 1]);
                    vertices.push_back(attrib.normals[3 * index.normal_index + 2]);
                } else {
                    vertices.push_back(0.0f); vertices.push_back(1.0f); vertices.push_back(0.0f);
                }
            }
        }
        vertexCount3D = vertices.size() / 6; 

        // ── THE MAGIC FIX: CPU AUTO-CENTERING & SCALING ──
        if (vertexCount3D > 0) {
            float minX = 999999.0f, minY = 999999.0f, minZ = 999999.0f;
            float maxX = -999999.0f, maxY = -999999.0f, maxZ = -999999.0f;
            
            // Find the physical boundaries of the model
            for (size_t i = 0; i < vertices.size(); i += 6) {
                float vx = vertices[i+0]; float vy = vertices[i+1]; float vz = vertices[i+2];
                if (vx < minX) minX = vx; if (vx > maxX) maxX = vx;
                if (vy < minY) minY = vy; if (vy > maxY) maxY = vy;
                if (vz < minZ) minZ = vz; if (vz > maxZ) maxZ = vz;
            }
            
            // Calculate center and maximum dimension
            float cx = (minX + maxX) / 2.0f;
            float cy = (minY + maxY) / 2.0f;
            float cz = (minZ + maxZ) / 2.0f;
            
            float maxDim = std::max(std::max(maxX - minX, maxY - minY), maxZ - minZ);
            if (maxDim == 0.0f) maxDim = 1.0f;
            
            // 1.5 ensures the car takes up 75% of your [-1 to 1] screen space
            float scale = 1.5f / maxDim; 
            
            // Push every vertex to the center and shrink it
            for (size_t i = 0; i < vertices.size(); i += 6) {
                vertices[i+0] = (vertices[i+0] - cx) * scale;
                vertices[i+1] = (vertices[i+1] - cy) * scale;
                vertices[i+2] = (vertices[i+2] - cz) * scale;
            }
        }

    } else {
        std::cout << "Warning: Failed to load car.obj! Check your file path.\n";
    }

    // 4. UPLOAD MESH TO GPU
    glGenVertexArrays(1, &vao3D);
    glGenBuffers(1, &vbo3D);

    glBindVertexArray(vao3D);
    glBindBuffer(GL_ARRAY_BUFFER, vbo3D);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
}
void Application::Update3DView() {
    if (!is3DViewActive) return;

    // ── 1. WAKE UP THE GPU CONTEXT ──
    // This tells Gorgon: "Make sure the graphics card is listening to ME right now!"
    this->window.activatecontext();

    // ── 2. LAZY INITIALIZATION ──
    static bool isInitialized = false;
    if (!isInitialized) {
        Init3D();
        isInitialized = true;
    }

    // ── 3. SAVE GORGON'S PREVIOUS GL STATE ──
    int previousFBO;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previousFBO);
    
    int oldViewport[4];
    glGetIntegerv(GL_VIEWPORT, oldViewport);

    // ── 4. BIND FBO AND RENDER 3D MODEL ──
    glBindFramebuffer(GL_FRAMEBUFFER, fbo3D);
    glViewport(0, 0, renderW, renderH);
    glEnable(GL_DEPTH_TEST);

    glClearColor(0.1f, 0.15f, 0.2f, 1.0f); // Dark dashboard background
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glUseProgram(shaderProgram3D);
    
    // Spin the car slightly every frame!
    modelRotation += 0.02f; 
    int angleLoc = glGetUniformLocation(shaderProgram3D, "u_angle");
    glUniform1f(angleLoc, modelRotation);

    glBindVertexArray(vao3D);
    glDrawArrays(GL_TRIANGLES, 0, vertexCount3D);
    glBindVertexArray(0);

    // ── 5. READ PIXELS FROM GPU TO CPU ──
    std::vector<unsigned char> rgba(renderW * renderH * 4);
    glReadPixels(0, 0, renderW, renderH, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());

    // ── 6. RESTORE GORGON'S STATE SO THE UI DOESN'T BREAK! ──
    glBindFramebuffer(GL_FRAMEBUFFER, previousFBO);
    glViewport(oldViewport[0], oldViewport[1], oldViewport[2], oldViewport[3]);
    glDisable(GL_DEPTH_TEST);

    // ── 7. VERTICALLY FLIP THE PIXELS ──
    int rowSize = renderW * 4;
    std::vector<unsigned char> flipped(renderW * renderH * 4);
    for (int y = 0; y < renderH; ++y) {
        int flippedY = renderH - 1 - y;
        std::memcpy(&flipped[flippedY * rowSize], &rgba[y * rowSize], rowSize);
    }

    // ── 8. DRAW TO THE UI LAYER ──
    model3DBitmap.Assign(flipped.data(), {static_cast<int>(renderW), static_cast<int>(renderH)}, Gorgon::Graphics::ColorMode::RGBA);
    model3DBitmap.Prepare();

    modelLayer.Clear();
    model3DBitmap.Draw(modelLayer, 690, 0); 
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
                
        // Hide D-Pads safely off screen without throwing a Dimension error!
        btnMoveUpFine.Move(-1000, -1000); btnMoveUpCoarse.Move(-1000, -1000);
        btnMoveDownFine.Move(-1000, -1000); btnMoveDownCoarse.Move(-1000, -1000);
        btnMoveLeftFine.Move(-1000, -1000); btnMoveLeftCoarse.Move(-1000, -1000);
        btnMoveRightFine.Move(-1000, -1000); btnMoveRightCoarse.Move(-1000, -1000);
                
        btnArmUpFine.Move(-1000, -1000); btnArmUpCoarse.Move(-1000, -1000);
        btnArmDownFine.Move(-1000, -1000); btnArmDownCoarse.Move(-1000, -1000);
        btnArmLeftFine.Move(-1000, -1000); btnArmLeftCoarse.Move(-1000, -1000);
        btnArmRightFine.Move(-1000, -1000); btnArmRightCoarse.Move(-1000, -1000);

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

        // Show D-Pads at your original anchor percentages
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