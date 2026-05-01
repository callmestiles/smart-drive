#define TINYOBJLOADER_IMPLEMENTATION
#include "tiny_obj_loader.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "Application.h"
#include "DPadWidget.h"
#include "JoystickWidget.h"
#include <Gorgon/Graphics/BlankImage.h>
#include <Gorgon/Widgets/DialogWindow.h>
#include <cstring>
#include <iostream>

Application::Application(UI::Window &window) : window(window) {
  window.Add(mainPanel);
  mainPanel.SetWidth(100_perc);
  mainPanel.SetHeight(100_perc);
  mainPanel.AttachOrganizer(mainOrganizer);
  buildMainContent();
  buildSettingsMenu();
  buildConnectionScreen();
  connectionModal.Show();

  buildModulesMenu();
  btnModules.ClickEvent.Register([this]() {
    this->modulesModal.Center();
    this->modulesModal.Show();
  });

  btnSettings.ClickEvent.Register([this]() {
    this->settingsModal.Center();
    this->settingsModal.Show();
  });

  profilePic.Import("profile.png");
  profilePic.Prepare();
  btnToggleView.ClickEvent.Register([this]() {
    this->is3DViewActive = !this->is3DViewActive;
    this->cameraLayer.Clear();
    this->modelLayer.Clear();
    if (this->is3DViewActive) {
      this->btnToggleView.Text = "VIEW: CAM";
      this->cameraLayer.Hide();
      this->modelLayer.Show();
      std::cout << "Switched to 3D Model View\n";
    } else {
      this->btnToggleView.Text = "VIEW: 3D";
      this->modelLayer.Hide();
      this->cameraLayer.Show();
      std::cout << "Switched to Camera Feed\n";
    }
  });

  btnToggleMode.ClickEvent.Register([this]() {
    this->isJoystickMode = !this->isJoystickMode;
    this->applyControlMode();
    std::cout << "Control Mode Switched!\n";
  });
  window.ResizedEvent.Register([this] {
    updateNavBarGraphics();

    this->updateControlSizes(this->currentControlScale);
    applyControlMode();
  });

  int pnlW = bottomContentPanel.GetInteriorSize().Width;
  int pnlH = bottomContentPanel.GetInteriorSize().Height;

  if (pnlW > 0 && pnlH > 0) {
    int leftX = (pnlW * 10) / 100;
    int rightX = ((pnlW * 90) / 100) - 260;
    int safeY = pnlH - 500;

    leftJoystick.move({leftX, safeY});
    leftDPad.move({leftX, safeY});

    rightJoystick.move({rightX, safeY});
    rightDPad.move({rightX, safeY});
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
        layout (location = 2) in vec3 aColor; 
        layout (location = 3) in vec2 aTexCoord; // <-- NEW: Texture Coordinates
        
        uniform float u_angle;
        out vec3 vNormal;
        out vec2 TexCoord; // <-- NEW: Pass to fragment shader
        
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
            TexCoord = aTexCoord; 
        }
    )";

  const char *fragmentShaderSource = R"(
        #version 330 core
        in vec3 vNormal;
        in vec2 TexCoord; 
        out vec4 FragColor;
        
        uniform sampler2D texture1; // <-- NEW: The actual image
        
        void main() {
            float ambientStrength = 0.6; 
            vec3 ambient = ambientStrength * vec3(1.0, 1.0, 1.0);
            
            vec3 norm = normalize(vNormal);
            vec3 lightDir = normalize(vec3(0.5, 1.0, 0.5)); 
            float diff = max(dot(norm, lightDir), 0.0);
            float diffuseStrength = 0.4;
            vec3 diffuse = diffuseStrength * diff * vec3(1.0, 1.0, 1.0); 
            
            vec3 finalLighting = ambient + diffuse;
            
            vec4 texColor = texture(texture1, TexCoord); // Grab the pixel!
            FragColor = texColor * vec4(finalLighting, 1.0);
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

  if (!ret) {
    std::cout << "Warning: Failed to load car.obj!\n";
    return; // Stop if the model doesn't load
  }

  std::vector<unsigned int> loadedTextures(materials.size(), 0);
  stbi_set_flip_vertically_on_load(true);

  for (size_t i = 0; i < materials.size(); i++) {
    if (!materials[i].diffuse_texname.empty()) {
      std::string texPath = materials[i].diffuse_texname;

      int width, height, nrChannels;
      unsigned char *data =
          stbi_load(texPath.c_str(), &width, &height, &nrChannels, 0);

      if (data) {
        unsigned int texID;
        glGenTextures(1, &texID);
        glBindTexture(GL_TEXTURE_2D, texID);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                        GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        GLenum format = (nrChannels == 4) ? GL_RGBA : GL_RGB;
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format,
                     GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);

        loadedTextures[i] = texID; // Save it to our list
        stbi_image_free(data);
      } else {
        std::cout << "Failed to load texture: " << texPath << "\n";
      }
    }
  }

  std::map<int, std::vector<float>> groupedVertices;

  float minX = 99999.0f, minY = 99999.0f, minZ = 99999.0f;
  float maxX = -99999.0f, maxY = -99999.0f, maxZ = -99999.0f;

  for (const auto &shape : shapes) {
    size_t index_offset = 0;
    for (size_t f = 0; f < shape.mesh.num_face_vertices.size(); f++) {
      int fv = shape.mesh.num_face_vertices[f];
      int mat_id =
          shape.mesh.material_ids[f]; // Which material does this triangle use?

      float r = 0.75f, g = 0.75f, b = 0.75f;
      if (mat_id >= 0 && mat_id < materials.size()) {
        r = materials[mat_id].diffuse[0];
        g = materials[mat_id].diffuse[1];
        b = materials[mat_id].diffuse[2];
      }

      for (size_t v = 0; v < fv; v++) {
        tinyobj::index_t idx = shape.mesh.indices[index_offset + v];

        float vx = attrib.vertices[3 * idx.vertex_index + 0];
        float vy = attrib.vertices[3 * idx.vertex_index + 1];
        float vz = attrib.vertices[3 * idx.vertex_index + 2];

        // Track bounding box for centering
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

        groupedVertices[mat_id].push_back(vx);
        groupedVertices[mat_id].push_back(vy);
        groupedVertices[mat_id].push_back(vz);

        if (idx.normal_index >= 0) {
          groupedVertices[mat_id].push_back(
              attrib.normals[3 * idx.normal_index + 0]);
          groupedVertices[mat_id].push_back(
              attrib.normals[3 * idx.normal_index + 1]);
          groupedVertices[mat_id].push_back(
              attrib.normals[3 * idx.normal_index + 2]);
        } else {
          groupedVertices[mat_id].push_back(0.0f);
          groupedVertices[mat_id].push_back(1.0f);
          groupedVertices[mat_id].push_back(0.0f);
        }

        groupedVertices[mat_id].push_back(r);
        groupedVertices[mat_id].push_back(g);
        groupedVertices[mat_id].push_back(b);

        if (idx.texcoord_index >= 0) {
          groupedVertices[mat_id].push_back(
              attrib.texcoords[2 * idx.texcoord_index + 0]);
          groupedVertices[mat_id].push_back(
              1.0f - attrib.texcoords[2 * idx.texcoord_index + 1]);
        } else {
          groupedVertices[mat_id].push_back(0.0f);
          groupedVertices[mat_id].push_back(0.0f);
        }
      }
      index_offset += fv;
    }
  }

  float cx = (minX + maxX) / 2.0f;
  float cy = (minY + maxY) / 2.0f;
  float cz = (minZ + maxZ) / 2.0f;
  float maxDim = std::max(std::max(maxX - minX, maxY - minY), maxZ - minZ);
  float scale = (maxDim == 0.0f) ? 1.0f : (1.5f / maxDim);

  for (auto &pair : groupedVertices) {
    int matID = pair.first;
    auto &verts = pair.second;

    for (size_t i = 0; i < verts.size(); i += 11) {
      verts[i + 0] = (verts[i + 0] - cx) * scale;
      verts[i + 1] = (verts[i + 1] - cy) * scale;
      verts[i + 2] = (verts[i + 2] - cz) * scale;
    }

    RenderBatch batch;
    batch.vertexCount = verts.size() / 11;
    batch.textureID = (matID >= 0 && matID < loadedTextures.size())
                          ? loadedTextures[matID]
                          : 0;

    glGenVertexArrays(1, &batch.vao);
    glGenBuffers(1, &batch.vbo);

    glBindVertexArray(batch.vao);
    glBindBuffer(GL_ARRAY_BUFFER, batch.vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(),
                 GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 11 * sizeof(float),
                          (void *)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 11 * sizeof(float),
                          (void *)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 11 * sizeof(float),
                          (void *)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, 11 * sizeof(float),
                          (void *)(9 * sizeof(float)));
    glEnableVertexAttribArray(3);

    glBindVertexArray(0);

    modelBatches.push_back(batch);
  }
}

void Application::Update3DView() {
  if (!is3DViewActive)
    return;
  if (showingCamera)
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

  glActiveTexture(GL_TEXTURE0);
  int texLocation = glGetUniformLocation(shaderProgram3D, "texture1");
  glUniform1i(texLocation, 0);
  for (const auto &batch : modelBatches) {
    glBindTexture(GL_TEXTURE_2D, batch.textureID);
    glBindVertexArray(batch.vao);
    glDrawArrays(GL_TRIANGLES, 0, batch.vertexCount);
  }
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
  lblConnectionStatus.SetText("STATUS: DISCONNECTED   ");
  lblSpeed.SetText("|   SPEED: --   ");
  lblBattery.SetText("|   BATT: --   ");
  lblIMU.SetText("|   IMU: --   ");
  lblGPS.SetText("|   GPS: --");

  lblConnectionStatus.SetHeight(4_u);
  lblSpeed.SetHeight(4_u);
  lblBattery.SetHeight(4_u);
  lblIMU.SetHeight(4_u);
  lblGPS.SetHeight(4_u);
  topTelemetryOrganizer << telemetrySpacer << lblConnectionStatus << lblSpeed
                        << lblBattery << lblIMU << lblGPS;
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

  leftJoystick.SetWidth(320_px);
  leftJoystick.SetHeight(320_px);
  leftDPad.SetWidth(320_px);
  leftDPad.SetHeight(320_px);

  rightJoystick.SetWidth(320_px);
  rightJoystick.SetHeight(320_px);
  rightDPad.SetWidth(320_px);
  rightDPad.SetHeight(320_px);
  bottomContentPanel.Add(leftJoystick);
  bottomContentPanel.Add(leftDPad);
  bottomContentPanel.Add(rightJoystick);
  bottomContentPanel.Add(rightDPad);

  leftJoystick.Move(20_px, 170_px);
  leftDPad.Move(20_px, 170_px);

  // Right side controllers: 700 pixels from the left, 170 pixels down
  rightJoystick.Move(700_px, 170_px);
  rightDPad.Move(700_px, 170_px);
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
      std::cout << "R-PAD: FORWARD (Slow)\n";
    if (btn == DPadWidget::Button::UP_COARSE)
      std::cout << "R-PAD: FORWARD (Fast)\n";
    if (btn == DPadWidget::Button::DOWN_FINE)
      std::cout << "R-PAD: REVERSE (Slow)\n";
    if (btn == DPadWidget::Button::DOWN_COARSE)
      std::cout << "R-PAD: REVERSE (Fast)\n";
    if (btn == DPadWidget::Button::LEFT_FINE)
      std::cout << "R-PAD: LEFT (Slow)\n";
    if (btn == DPadWidget::Button::LEFT_COARSE)
      std::cout << "R-PAD: LEFT (Fast)\n";
    if (btn == DPadWidget::Button::RIGHT_FINE)
      std::cout << "R-PAD: RIGHT (Slow)\n";
    if (btn == DPadWidget::Button::RIGHT_COARSE)
      std::cout << "R-PAD: RIGHT (Fast)\n";
    if (btn == DPadWidget::Button::NONE)
      std::cout << "R-PAD: STOP\n";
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

void Application::UpdateCameraView() {
  if (is3DViewActive)
    return;
  int camW = 700;
  int camH = 480;
  std::vector<unsigned char> cameraPixels(camW * camH * 4);
  for (size_t i = 0; i < cameraPixels.size(); i += 4) {
    unsigned char noise = rand() % 255;
    cameraPixels[i + 0] = noise; // R
    cameraPixels[i + 1] = noise; // G
    cameraPixels[i + 2] = noise; // B
    cameraPixels[i + 3] = 255;   // Alpha (100% visible)
  }
  cameraBitmap.Assign(cameraPixels.data(), {camW, camH},
                      Gorgon::Graphics::ColorMode::RGBA);
  cameraBitmap.Prepare();

  cameraLayer.Clear();
  cameraBitmap.Draw(cameraLayer, 750, 0);
}

void Application::buildSettingsMenu() {
  settingsModal.AllowMovement(true);
  settingsModal.ShowCloseButton(); // Engine handles the "X" automatically!

  // Make the dialog a nice comfortable size
  settingsModal.SetWidth(500_px);
  settingsModal.SetHeight(300_px);

  lblControlSize.Text = "Select the Controller Size:";
  lblControlSize.SetWidth(400_px);
  lblControlSize.SetHeight(40_px);
  lblControlSize.Move(30_px, 30_px);

  // Configure the BIG Custom Buttons
  btnSizeSmall.Text = "Small";
  btnSizeNormal.Text = "Normal";
  btnSizeLarge.Text = "Large";

  // Set them to be nice and chunky (120x60)
  auto btnW = 120_px;
  auto btnH = 60_px;

  btnSizeSmall.SetWidth(btnW);
  btnSizeSmall.SetHeight(btnH);
  btnSizeNormal.SetWidth(btnW);
  btnSizeNormal.SetHeight(btnH);
  btnSizeLarge.SetWidth(btnW);
  btnSizeLarge.SetHeight(btnH);

  // Spread them out evenly across the dialog
  btnSizeSmall.Move(30_px, 120_px);
  btnSizeNormal.Move(180_px, 120_px);
  btnSizeLarge.Move(330_px, 120_px);

  // Apply the scaling logic (Notice there is NO "delete" or "close" here
  // anymore!)
  btnSizeSmall.ClickEvent.Register(
      [this]() { this->updateControlSizes(0.7f); });
  btnSizeNormal.ClickEvent.Register(
      [this]() { this->updateControlSizes(1.0f); });
  btnSizeLarge.ClickEvent.Register(
      [this]() { this->updateControlSizes(1.3f); });

  // Add everything to the modal
  settingsModal.Add(lblControlSize);
  settingsModal.Add(btnSizeSmall);
  settingsModal.Add(btnSizeNormal);
  settingsModal.Add(btnSizeLarge);

  // Add the modal to the main window, center it, and keep it hidden until
  // needed
  window.Add(settingsModal);
  settingsModal.Center();
  settingsModal.Hide();
}

void Application::ShowSettingsDialog() {
  auto *dlg = new Widgets::DialogWindow("SYSTEM SETTINGS");
  dlg->AllowMovement(true);
  dlg->ShowCloseButton();
  dlg->SetWidth(400_px);
  dlg->SetHeight(200_px);

  auto *msg = new Widgets::Label("Select the Controller Size:");
  msg->SetWidth(360_px);
  msg->SetHeight(40_px);
  msg->Move(20_px, 20_px);

  dlg->Add(*msg);
  dlg->Own(*msg);
  dlg->AddButton("Small", [this, dlg]() {
    this->updateControlSizes(0.7f);
    dlg->Close();
    delete dlg;
  });

  dlg->AddButton("Normal", [this, dlg]() {
    this->updateControlSizes(1.0f);
    dlg->Close();
    delete dlg;
  });

  dlg->AddButton("Large", [this, dlg]() {
    this->updateControlSizes(1.3f);
    dlg->Close();
    delete dlg;
  });

  dlg->Center();
  dlg->Show();
}

void Application::updateControlSizes(float scaleMultiplier) {
  this->currentControlScale = scaleMultiplier;

  int newSize = static_cast<int>(320 * scaleMultiplier);
  int diffX = (newSize - 320) / 2;
  int diffY = diffX;

  if (scaleMultiplier > 1.0f) {
    diffY += 40;
  }

  leftJoystick.Hide();
  leftDPad.Hide();
  rightJoystick.Hide();
  rightDPad.Hide();

  auto safeSize = operator""_px(static_cast<unsigned long long>(newSize));

  int pnlW = bottomContentPanel.GetInteriorSize().Width;
  int pnlH = bottomContentPanel.GetInteriorSize().Height;

  int originalLeftX = (pnlW * 10) / 100;
  int originalRightX = ((pnlW * 90) / 100) - 260;
  int originalY = pnlH - 500;

  auto safeLeftX = operator""_px(
      static_cast<unsigned long long>(originalLeftX - diffX));
  auto safeRightX = operator""_px(
      static_cast<unsigned long long>(originalRightX - diffX));
  auto safeY = operator""_px(
      static_cast<unsigned long long>(originalY - diffY));

  leftJoystick.SetWidth(safeSize);
  leftJoystick.SetHeight(safeSize);
  leftDPad.SetWidth(safeSize);
  leftDPad.SetHeight(safeSize);
  rightJoystick.SetWidth(safeSize);
  rightJoystick.SetHeight(safeSize);
  rightDPad.SetWidth(safeSize);
  rightDPad.SetHeight(safeSize);

  leftJoystick.Move(safeLeftX, safeY);
  leftDPad.Move(safeLeftX, safeY);
  rightJoystick.Move(safeRightX, safeY);
  rightDPad.Move(safeRightX, safeY);

  applyControlMode();
}

void Application::buildConnectionScreen() {
  connectionModal.SetWidth(600_px);
  connectionModal.SetHeight(400_px);
  connectionModal.AllowMovement(true);

  lblStatus.Text = "System Status: DISCONNECTED";
  lblStatus.SetWidth(500_px);
  lblStatus.SetHeight(40_px);
  lblStatus.Move(30_px, 30_px);

  lblDeviceList.Text = "AVAILABLE HARDWARE:\n"
                       "> SmartDrive Chassis (v2.1)\n"
                       "> Forward Camera Feed (Active)\n"
                       "> 6-Axis IMU Module\n"
                       "> GPS Telemetry\n\n"
                       "Select target to initialize connection...";
  lblDeviceList.SetWidth(500_px);
  lblDeviceList.SetHeight(150_px);
  lblDeviceList.Move(30_px, 90_px);

  btnConnect.Text = "CONNECT TO ROVER";
  btnConnect.SetWidth(200_px);
  btnConnect.SetHeight(60_px);
  btnConnect.Move(200_px, 280_px); // Centered at the bottom

  btnConnect.ClickEvent.Register([this]() {
    this->isConnected = true;
    this->updateTelemetryText();
    this->connectionModal.Hide();
  });

  connectionModal.Add(lblStatus);
  connectionModal.Add(lblDeviceList);
  connectionModal.Add(btnConnect);

  window.Add(connectionModal);
  connectionModal.Center();
}

void Application::updateTelemetryText() {
  if (isConnected) {
    lblConnectionStatus.SetText("STATUS: CONNECTED   ");
    lblSpeed.SetText("|   SPEED: 0 km/h   ");
    lblBattery.SetText("|   BATT: 95%   ");
    lblIMU.SetText("|   IMU: 45.0   ");
    lblGPS.SetText("|   GPS: 35.1503");
  } else {
    lblConnectionStatus.SetText("STATUS: DISCONNECTED   ");
    lblSpeed.SetText("|   SPEED: --   ");
    lblBattery.SetText("|   BATT: --   ");
    lblIMU.SetText("|   IMU: --   ");
    lblGPS.SetText("|   GPS: --");
  }
}

void Application::buildModulesMenu() {
  modulesModal.AllowMovement(true);
  modulesModal.ShowCloseButton();

  modulesModal.SetWidth(500_px);
  modulesModal.SetHeight(350_px);
  lblModuleList.Text = "CURRENT CAPABILITY MATRIX\n\n"
                       "[ OK ] SmartDrive Motor Controller\n"
                       "[ OK ] Main Telemetry Feed\n"
                       "[ OK ] 6-Axis IMU Sensor\n"
                       "[ WARN ] GPS Module (No Lock)\n"
                       "[ FAIL ] Lidar Scanner (Not Detected)\n"
                       "[ OK ] Forward Camera Feed\n";

  lblModuleList.SetWidth(450_px);
  lblModuleList.SetHeight(250_px);
  lblModuleList.Move(30_px, 30_px);

  modulesModal.Add(lblModuleList);

  window.Add(modulesModal);
  modulesModal.Center();
  modulesModal.Hide();
}
// -----------------------------------

bool Application::Quit() { return true; }