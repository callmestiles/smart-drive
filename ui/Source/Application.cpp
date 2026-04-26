// THIS MUST BE DEFINED EXACTLY ONCE BEFORE INCLUDING THE HEADER
#define TINYOBJLOADER_IMPLEMENTATION
#include "tiny_obj_loader.h"

#include "Application.h"
#include "DPadWidget.h"
#include "JoystickWidget.h"
#include <Gorgon/Graphics/BlankImage.h>
#include <cstring>
#include <iostream>

Application::Application(UI::Window &window) : window(window) {
  window.Add(mainPanel);
  mainPanel.SetWidth(100_perc);
  mainPanel.SetHeight(100_perc);
  mainPanel.AttachOrganizer(mainOrganizer);

  buildMainContent();
  profilePic.Import("profile.png");
  profilePic.Prepare();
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
  window.ResizedEvent.Register([this] {
    updateNavBarGraphics();

    int winW = mainPanel.GetInteriorSize().Width;
    int winH = mainPanel.GetInteriorSize().Height;

    if (winW > 0 && winH > 0) {
      int leftJoyX = (winW * 15) / 100;
      int rightJoyX = (winW * 82) / 100;
      int joyY = (winH * 45) / 100;

      leftJoystick.Move(leftJoyX, joyY);
      leftDPad.Move(leftJoyX, joyY);

      rightJoystick.Move(rightJoyX, joyY);
      rightDPad.Move(rightJoyX, joyY);
    }

    applyControlMode();
  });

  int winW = mainPanel.GetInteriorSize().Width;
  int winH = mainPanel.GetInteriorSize().Height;

  if (winW > 0 && winH > 0) {
    int leftJoyX = (winW * 15) / 100;
    int rightJoyX = (winW * 82) / 100;
    int joyY = (winH * 45) / 100;

    leftJoystick.Move(leftJoyX, joyY);
    leftDPad.Move(leftJoyX, joyY);

    rightJoystick.Move(rightJoyX, joyY);
    rightDPad.Move(rightJoyX, joyY);
  }
}

void Application::Init3D() {
  int previousFBO;
  glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previousFBO);

  glGenFramebuffers(1, &fbo3D);
  glBindFramebuffer(GL_FRAMEBUFFER, fbo3D);

  glGenTextures(1, &colorTex3D);
  glBindTexture(GL_TEXTURE_2D, colorTex3D);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, renderW, renderH, 0, GL_RGBA,
               GL_UNSIGNED_BYTE, NULL);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                         colorTex3D, 0);

  glGenRenderbuffers(1, &depthRb3D);
  glBindRenderbuffer(GL_RENDERBUFFER, depthRb3D);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, renderW,
                        renderH);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                            GL_RENDERBUFFER, depthRb3D);

  glBindFramebuffer(GL_FRAMEBUFFER, previousFBO);

  const char *vertexShaderSource = R"(
        #version 330 core
        layout (location = 0) in vec3 aPos;
        layout (location = 1) in vec3 aNormal;
        uniform float u_angle;
        out vec3 vNormal;
        void main() {
            float c = cos(u_angle);
            float s = sin(u_angle);
            mat4 rot = mat4(
                c, 0.0, -s, 0.0,
                0.0, 1.0, 0.0, 0.0,
                s, 0.0, c, 0.0,
                0.0, 0.0, 0.0, 1.0
            );
            
            vec4 pos = rot * vec4(aPos, 1.0); 
            gl_Position = vec4(pos.x, pos.y, pos.z * 0.1, 1.0);
            vNormal = mat3(rot) * aNormal;
        }
    )";

  const char *fragmentShaderSource = R"(
        #version 330 core
        in vec3 vNormal;
        out vec4 FragColor;
        void main() {
            vec3 norm = normalize(vNormal);
            vec3 lightDir = normalize(vec3(0.5, 1.0, 0.5)); 
            float diff = max(dot(norm, lightDir), 0.3); 
            
            vec3 objectColor = vec3(0.2, 0.7, 0.9);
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

  tinyobj::attrib_t attrib;
  std::vector<tinyobj::shape_t> shapes;
  std::vector<tinyobj::material_t> materials;
  std::string warn, err;

  bool ret =
      tinyobj::LoadObj(&attrib, &shapes, &materials, &warn, &err, "car.obj");

  std::vector<float> vertices;
  if (ret) {
    for (const auto &shape : shapes) {
      for (const auto &index : shape.mesh.indices) {
        vertices.push_back(attrib.vertices[3 * index.vertex_index + 0]);
        vertices.push_back(attrib.vertices[3 * index.vertex_index + 1]);
        vertices.push_back(attrib.vertices[3 * index.vertex_index + 2]);

        if (index.normal_index >= 0) {
          vertices.push_back(attrib.normals[3 * index.normal_index + 0]);
          vertices.push_back(attrib.normals[3 * index.normal_index + 1]);
          vertices.push_back(attrib.normals[3 * index.normal_index + 2]);
        } else {
          vertices.push_back(0.0f);
          vertices.push_back(1.0f);
          vertices.push_back(0.0f);
        }
      }
    }
    vertexCount3D = vertices.size() / 6;

    if (vertexCount3D > 0) {
      float minX = 999999.0f, minY = 999999.0f, minZ = 999999.0f;
      float maxX = -999999.0f, maxY = -999999.0f, maxZ = -999999.0f;

      for (size_t i = 0; i < vertices.size(); i += 6) {
        float vx = vertices[i + 0];
        float vy = vertices[i + 1];
        float vz = vertices[i + 2];
        if (vx < minX)
          minX = vx;
        if (vx > maxX)
          maxX = vx;
        if (vy < minY)
          minY = vy;
        if (vy > maxY)
          maxY = vy;
        if (vz < minZ)
          minZ = vz;
        if (vz > maxZ)
          maxZ = vz;
      }

      float cx = (minX + maxX) / 2.0f;
      float cy = (minY + maxY) / 2.0f;
      float cz = (minZ + maxZ) / 2.0f;

      float maxDim = std::max(std::max(maxX - minX, maxY - minY), maxZ - minZ);
      if (maxDim == 0.0f)
        maxDim = 1.0f;

      float scale = 1.5f / maxDim;

      for (size_t i = 0; i < vertices.size(); i += 6) {
        vertices[i + 0] = (vertices[i + 0] - cx) * scale;
        vertices[i + 1] = (vertices[i + 1] - cy) * scale;
        vertices[i + 2] = (vertices[i + 2] - cz) * scale;
      }
    }
  } else {
    std::cout << "Warning: Failed to load car.obj!\n";
  }

  glGenVertexArrays(1, &vao3D);
  glGenBuffers(1, &vbo3D);

  glBindVertexArray(vao3D);
  glBindBuffer(GL_ARRAY_BUFFER, vbo3D);
  glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float),
               vertices.data(), GL_STATIC_DRAW);

  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void *)0);
  glEnableVertexAttribArray(0);

  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
                        (void *)(3 * sizeof(float)));
  glEnableVertexAttribArray(1);

  glBindVertexArray(0);
}

void Application::Update3DView() {
  if (!is3DViewActive)
    return;

  this->window.activatecontext();

  static bool isInitialized = false;
  if (!isInitialized) {
    Init3D();
    isInitialized = true;
  }

  int previousFBO;
  glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previousFBO);

  int oldViewport[4];
  glGetIntegerv(GL_VIEWPORT, oldViewport);

  glBindFramebuffer(GL_FRAMEBUFFER, fbo3D);
  glViewport(0, 0, renderW, renderH);
  glEnable(GL_DEPTH_TEST);

  glClearColor(0.1f, 0.15f, 0.2f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  glUseProgram(shaderProgram3D);

  modelRotation += 0.02f;
  int angleLoc = glGetUniformLocation(shaderProgram3D, "u_angle");
  glUniform1f(angleLoc, modelRotation);

  glBindVertexArray(vao3D);
  glDrawArrays(GL_TRIANGLES, 0, vertexCount3D);
  glBindVertexArray(0);

  std::vector<unsigned char> rgba(renderW * renderH * 4);
  glReadPixels(0, 0, renderW, renderH, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());

  glBindFramebuffer(GL_FRAMEBUFFER, previousFBO);
  glViewport(oldViewport[0], oldViewport[1], oldViewport[2], oldViewport[3]);
  glDisable(GL_DEPTH_TEST);

  int rowSize = renderW * 4;
  std::vector<unsigned char> flipped(renderW * renderH * 4);
  for (int y = 0; y < renderH; ++y) {
    int flippedY = renderH - 1 - y;
    std::memcpy(&flipped[flippedY * rowSize], &rgba[y * rowSize], rowSize);
  }

  model3DBitmap.Assign(flipped.data(), {renderW, renderH},
                       Gorgon::Graphics::ColorMode::RGBA);
  model3DBitmap.Prepare();

  modelLayer.Clear();
  model3DBitmap.Draw(modelLayer, 690, 0);
}

void Application::buildMainContent() {
  topNavBarPanel.SetWidth(100_perc);
  topNavBarPanel.SetHeight(12_perc);
  topNavBarPanel.AttachOrganizer(topNavBarOrganizer);
  buildNavBar();

  topTelemetryPanel.SetWidth(100_perc);
  topTelemetryPanel.SetHeight(13_perc);
  topTelemetryPanel.AttachOrganizer(topTelemetryOrganizer);
  buildTelemetry();

  bottomContentPanel.SetWidth(100_perc);
  bottomContentPanel.SetHeight(75_perc);
  buildHUD();

  mainOrganizer << topNavBarPanel << mainOrganizer.Break << topTelemetryPanel
                << mainOrganizer.Break << bottomContentPanel;
}

void Application::buildNavBar() {
  navBarTitleLabel.SetText("SmartDrive");
  navBarTitleLabel.SetHeight(100_perc);
  navBarTitleLabel.SetWidth(20_perc);
  navBarLeftSpacer.SetHeight(1_u);
  navBarLeftSpacer.SetWidth(10_perc);

  btnDashboard.Text = "Dashboard";
  btnAINav.Text = "AI Navigation";
  btnModules.Text = "Modules";
  btnSettings.Text = "Settings";

  btnDashboard.SetWidth(12_perc);
  btnDashboard.SetHeight(70_perc);
  btnAINav.SetWidth(12_perc);
  btnAINav.SetHeight(70_perc);
  btnModules.SetWidth(12_perc);
  btnModules.SetHeight(70_perc);
  btnSettings.SetWidth(12_perc);
  btnSettings.SetHeight(70_perc);

  navBarDisplay.SetHeight(100_perc);
  navBarDisplay.SetWidth(12_perc);
  navBarDisplay.GetLayer().Add(navBarLayer);

  topNavBarOrganizer << navBarTitleLabel << navBarLeftSpacer << btnDashboard
                     << btnAINav << btnModules << btnSettings << navBarDisplay;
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

  topTelemetryOrganizer << telemetrySpacer << lblSpeed << lblBattery << lblIMU
                        << lblGPS;
}

void Application::buildHUD() {
  cameraFeed.SetWidth(100_perc);
  cameraFeed.SetHeight(100_perc);
  cameraFeed.GetLayer().Add(cameraLayer);
  cameraFeed.GetLayer().Add(modelLayer);

  bottomContentPanel.Add(cameraFeed);

  lblMoveControl.SetText("Movement Control");
  lblMoveControl.SetWidth(15_u);
  lblMoveControl.SetHeight(3_u);
  lblArmControl.SetText("Arm Control");
  lblArmControl.SetWidth(15_u);
  lblArmControl.SetHeight(3_u);

  bottomContentPanel.Add(lblMoveControl);
  bottomContentPanel.Add(lblArmControl);

  leftJoystick.Initialize(window, cameraLayer, 260);
  leftDPad.Initialize(window, cameraLayer, 260);
  rightJoystick.Initialize(window, cameraLayer, 260);
  rightDPad.Initialize(window, cameraLayer, 260);

  leftJoystick.OnValueChanged = [](int x, int y) {};

  leftDPad.OnButtonChanged = [](DPadWidget::Button btn) {
    if (btn == DPadWidget::Button::UP_FINE)
      std::cout << "D-PAD: FORWARD (Slow)\n";
    if (btn == DPadWidget::Button::UP_COARSE)
      std::cout << "D-PAD: FORWARD (Fast)\n";
    if (btn == DPadWidget::Button::DOWN_FINE)
      std::cout << "D-PAD: REVERSE (Slow)\n";
    if (btn == DPadWidget::Button::DOWN_COARSE)
      std::cout << "D-PAD: REVERSE (Fast)\n";
    if (btn == DPadWidget::Button::LEFT_FINE)
      std::cout << "D-PAD: LEFT (Slow)\n";
    if (btn == DPadWidget::Button::LEFT_COARSE)
      std::cout << "D-PAD: LEFT (Fast)\n";
    if (btn == DPadWidget::Button::RIGHT_FINE)
      std::cout << "D-PAD: RIGHT (Slow)\n";
    if (btn == DPadWidget::Button::RIGHT_COARSE)
      std::cout << "D-PAD: RIGHT (Fast)\n";
    if (btn == DPadWidget::Button::NONE)
      std::cout << "D-PAD: STOP\n";
  };

  rightJoystick.OnValueChanged = [](int x, int y) {};
  rightDPad.OnButtonChanged = [](DPadWidget::Button btn) {
    if (btn == DPadWidget::Button::UP_FINE)
      std::cout << "D-PAD: FORWARD (Slow)\n";
    if (btn == DPadWidget::Button::UP_COARSE)
      std::cout << "D-PAD: FORWARD (Fast)\n";
    if (btn == DPadWidget::Button::DOWN_FINE)
      std::cout << "D-PAD: REVERSE (Slow)\n";
    if (btn == DPadWidget::Button::DOWN_COARSE)
      std::cout << "D-PAD: REVERSE (Fast)\n";
    if (btn == DPadWidget::Button::LEFT_FINE)
      std::cout << "D-PAD: LEFT (Slow)\n";
    if (btn == DPadWidget::Button::LEFT_COARSE)
      std::cout << "D-PAD: LEFT (Fast)\n";
    if (btn == DPadWidget::Button::RIGHT_FINE)
      std::cout << "D-PAD: RIGHT (Slow)\n";
    if (btn == DPadWidget::Button::RIGHT_COARSE)
      std::cout << "D-PAD: RIGHT (Fast)\n";
    if (btn == DPadWidget::Button::NONE)
      std::cout << "D-PAD: STOP\n";
  };

  btnBoost.Text = "BOOST";
  btnEStop.Text = "E-STOP";
  btnLights.Text = "LIGHTS";
  btnToggleView.Text = "VIEW: 3D";
  btnToggleMode.Text = "MODE: D-PAD";

  auto bw = 12_perc, bh = 4_u;
  btnBoost.SetWidth(bw);
  btnBoost.SetHeight(bh);
  btnEStop.SetWidth(bw);
  btnEStop.SetHeight(bh);
  btnLights.SetWidth(bw);
  btnLights.SetHeight(bh);
  btnToggleView.SetWidth(bw);
  btnToggleView.SetHeight(bh);
  btnToggleMode.SetWidth(bw);
  btnToggleMode.SetHeight(bh);

  bottomContentPanel.Add(btnBoost);
  bottomContentPanel.Add(btnEStop);
  bottomContentPanel.Add(btnLights);
  bottomContentPanel.Add(btnToggleView);
  bottomContentPanel.Add(btnToggleMode);

  btnBoost.Move(12_perc, 82_perc);
  btnEStop.Move(28_perc, 82_perc);
  btnLights.Move(44_perc, 82_perc);
  btnToggleView.Move(60_perc, 82_perc);
  btnToggleMode.Move(76_perc, 82_perc);

  lblMoveControl.Move(12_perc, 30_perc);
  lblArmControl.Move(80_perc, 30_perc);

  applyControlMode();
}

void Application::applyControlMode() {
  if (isJoystickMode) {
    btnToggleMode.Text = "MODE: JOY";
    leftDPad.Hide();
    rightDPad.Hide();
    leftJoystick.Show();
    rightJoystick.Show();
  } else {
    btnToggleMode.Text = "MODE: D-PAD";
    leftJoystick.Hide();
    rightJoystick.Hide();
    leftDPad.Show();
    rightDPad.Show();
  }
}

bool Application::Quit() { return true; }