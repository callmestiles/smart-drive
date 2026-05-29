#define TINYOBJLOADER_IMPLEMENTATION
#include "tiny_obj_loader.h"

#define STB_IMAGE_IMPLEMENTATION
#include "Application.h"
#include "DPadWidget.h"
#include "DynamicUIBuilder.h"
#include "JoystickWidget.h"
#include "ThemeSetting.h"
#include "json.hpp"
#include "opx/core/OpxSession.h"
#include "opx/generated/EspController.h"
#include "opx/generated/IndicatorBoardController.h"
#include "opx/generated/SettingIDs.h"
#include "opx/generated/TelemetrySourceIDs.h"
#include "stb_image.h"
#include <Gorgon/Graphics/BlankImage.h>
#include <Gorgon/Widgets/Checkbox.h>
#include <Gorgon/Widgets/DialogWindow.h>
#include <Gorgon/Widgets/Panel.h>
#include <cstring>
#include <fstream>
#include <iostream>

using json = nlohmann::json;
auto roverManifest = json::object();

Application::Application(Gorgon::UI::Window &window) : window(window) {
  std::ifstream file("ui.json");
  if (file.is_open()) {
    std::string jsonString((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
    roverManifest = json::parse(jsonString);
  } else {
    std::cerr << "WARNING: ui.json missing! Using empty manifest.\n";
    roverManifest = json::object();
  }

  opxSession.onSetting([this](const SettingsData &setting, uint8_t srcID) {
    // Just like telemetry, SettingsData inherits from ValueSource,
    // so we have to unpack it safely based on its type!

    std::cout << "[SETTING RECEIVED] ID: " << setting.settingsID << "\n";

    // TODO: Map these incoming values to UI widgets (like setting a
    // slider's current position to match the hardware's OLED brightness).
  });

  opxSession.onTelemetry([this](const Telemetry &t, uint8_t srcID) {
    // 1. Safe extraction of the actual value from the ValueSource wrapper
    std::string displayString = "";

    try {
      // Check the internal type flag to unpack the memory safely
      switch (t.getType()) {
      case ValueType::FLOAT: {
        char buffer[32];
        snprintf(buffer, sizeof(buffer), "%.2f", t.unpack<float>());
        displayString = buffer;
        break;
      }
      case ValueType::INT16:
        displayString = std::to_string(t.unpack<int16_t>());
        break;
      case ValueType::UINT16:
        displayString = std::to_string(t.unpack<uint16_t>());
        break;
      case ValueType::UINT8:
        displayString = std::to_string(t.unpack<uint8_t>());
        break;
      case ValueType::INT8:
        displayString = std::to_string(t.unpack<int8_t>());
        break;
      case ValueType::INT32:
        displayString = std::to_string(t.unpack<int32_t>());
        break;
      case ValueType::UINT32:
        displayString = std::to_string(t.unpack<uint32_t>());
        break;
      case ValueType::STRING:
        displayString = std::string(t.unpackString());
        break;
      case ValueType::EMPTY:
        displayString = "[EMPTY DATA]";
        break;
      default:
        displayString = "[UNKNOWN TYPE]";
        break;
      }
    } catch (const std::exception &e) {
      std::cerr << "[TELEMETRY ERROR] Failed to unpack telemetry from source "
                << t.sourceID << ": " << e.what() << "\n";
      displayString = "[ERR]";
    }

    // 2. Check if we have a UI label registered for this specific device and
    // sensor ID
    if (this->activeTelemetryLabels.count(srcID) > 0 &&
        this->activeTelemetryLabels[srcID].count(t.sourceID) > 0) {

      auto *lbl = this->activeTelemetryLabels[srcID][t.sourceID];

      // 3. Extract the original metric name by slicing off the "[Waiting...]"
      // or previous value
      std::string currentText = lbl->GetText();
      size_t colonPos = currentText.find(":");
      if (colonPos != std::string::npos) {
        std::string metricName = currentText.substr(0, colonPos);

        // Update the Gorgon UI safely!
        lbl->SetText(metricName + ": " + displayString);
      }
    } else {
      // SAFE FALLBACK: If the label isn't in the UI registry, just print it to
      // console
      std::cout << "[TELEMETRY LOG] Device " << (int)srcID
                << " | Sensor ID: " << t.sourceID
                << " | Value: " << displayString << "\n";
    }
  });

  opxSession.onCommandResponse([this](const CommandResponse &r, uint8_t srcID) {
    if (r.status == ProtocolConstants::ResponseStatus::OK) {
      std::cout << "[NETWORK] Command 0x" << std::hex << r.commandType
                << " OK\n";
    } else {
      std::cout << "[NETWORK] Command 0x" << std::hex << r.commandType
                << " FAILED\n";
    }
  });

  // Use a captureless callback so it can be converted to a C-style function
  // pointer; use the provided context pointer (ctx) to access the Application
  // instance.
  opxSession.onDeviceConnected(
      [](uint8_t typeShift, uint8_t transportID, void *ctx) {
        Application *app = static_cast<Application *>(ctx);
        std::cout << "[ONLINE] Device typeShift=" << (int)typeShift
                  << " connected at ID " << (int)transportID << ".\n";

        if (app) {
          app->lblConnectionStatus.SetText("STATUS: CONNECTED");

          // 1. Determine the correct JSON filename based on typeShift
          std::string filename = "";
          if (typeShift == 0)
            filename = "/home/daniel/Documents/immacula22146220smartdrive_251/"
                       "middleware/devices/IndicatorBoard.json";
          else if (typeShift == 1)
            filename = "/home/daniel/Documents/immacula22146220smartdrive_251/"
                       "middleware/devices/EspBoard.json";
          else if (typeShift == 2)
            filename = "/home/daniel/Documents/immacula22146220smartdrive_251/"
                       "middleware/devices/TempBoard.json";

          // 2. Load and parse the JSON using std::ifstream
          json hardwareJson;
          if (!filename.empty()) {
            try {
              std::ifstream file(filename);
              if (file.is_open()) {
                // nlohmann::json can parse directly from the input stream
                hardwareJson = json::parse(file);
              } else {
                std::cerr << "[SYSTEM] Could not open file: " << filename
                          << "\n";
              }
            } catch (const json::parse_error &e) {
              std::cerr << "[SYSTEM] JSON parse error in " << filename << ": "
                        << e.what() << "\n";
            } catch (const std::exception &e) {
              std::cerr << "[SYSTEM] Error loading JSON for typeShift "
                        << (int)typeShift << ": " << e.what() << "\n";
            }
          } else {
            std::cerr << "[SYSTEM] Unknown typeShift: " << (int)typeShift
                      << ". No JSON mapped.\n";
          }

          // 3. If we successfully loaded a matching device JSON, build the UI
          // dynamically!
          if (!hardwareJson.empty()) {
            Gorgon::Widgets::Panel *newDevicePanel =
                DynamicUIBuilder::BuildDevicePanel(
                    app->opxSession, transportID, hardwareJson,
                    roverManifest, // This is your loaded ui.json manifest
                    app->activeTelemetryLabels
                        [transportID] // Save the generated labels here!
                );

            // 4. Add it to your main content layout
            app->bottomContentPanel.Add(*newDevicePanel);

            // If you are using your dashboardOrganizer to position things,
            // append it there too:
            // *(app->dashboardOrganizer) << *newDevicePanel <<
            // app->dashboardOrganizer->Break;
          }
        }
      },
      this);

  opxSession.onDeviceDisconnected(
      [](uint8_t typeShift, uint8_t transportID, void *ctx) {
        Application *app = static_cast<Application *>(ctx);
        std::cout << "[OFFLINE] Device typeShift=" << (int)typeShift
                  << " disconnected!\n";

        if (app) {
          app->lblConnectionStatus.SetText(
              "STATUS: DISCONNECTED (Or partial loss)");

          // TODO: We will need a way to clear the specific Gorgon Panel
          // that we generated for this device, so the user can't click dead
          // buttons.
        }
      },
      this);

  // 2. Configure Heartbeats (New in v0.2)
  opxSession.setHeartbeatInterval(1000);
  opxSession.setDeviceTimeout(5000);

  window.Add(mainPanel);
  mainPanel.SetWidth(100_perc);
  mainPanel.SetHeight(100_perc);
  mainPanel.AttachOrganizer(mainOrganizer);
  mainPanel.EnableScroll(false, false);
  topNavBarPanel.EnableScroll(false, false);
  topTelemetryPanel.EnableScroll(false, false);
  bottomContentPanel.EnableScroll(false, false);

  buildMainContent();
  buildSettingsMenu();
  buildConnectionScreen();
  connectionModal.Show();

  buildModulesMenu();
  btnModules.ClickEvent.Register([this]() {
    this->modulesModal.Center();
    this->modulesModal.Show();
  });

  btnSettings.ClickEvent.Register([this]() { this->ShowSettingsDialog(); });

  profilePic.Import("profile.png");
  profilePic.Prepare();

  window.ResizedEvent.Register([this] {
    updateNavBarGraphics();
    this->updateControlSizes(this->currentControlScale);
    applyControlMode();
  });

  updateControlSizes(1.0f);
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
        layout (location = 3) in vec2 aTexCoord;
        
        uniform float u_angle;
        out vec3 vNormal;
        out vec2 TexCoord;
        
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
        
        uniform sampler2D texture1;
        
        void main() {
            float ambientStrength = 0.6; 
            vec3 ambient = ambientStrength * vec3(1.0, 1.0, 1.0);
            
            vec3 norm = normalize(vNormal);
            vec3 lightDir = normalize(vec3(0.5, 1.0, 0.5)); 
            float diff = max(dot(norm, lightDir), 0.0);
            float diffuseStrength = 0.4;
            vec3 diffuse = diffuseStrength * diff * vec3(1.0, 1.0, 1.0); 
            
            vec3 finalLighting = ambient + diffuse;
            vec4 texColor = texture(texture1, TexCoord); 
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
    return;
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

        loadedTextures[i] = texID;
        stbi_image_free(data);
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
      int mat_id = shape.mesh.material_ids[f];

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
  std::string deviceName = roverManifest.value("device", "SmartDrive");
  navBarTitleLabel.SetText(deviceName);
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

void Application::ShowSettingsDialog() {
  auto *dlg = new Gorgon::Widgets::DialogWindow("Application Settings");
  dlg->AllowMovement(true);
  dlg->SetWidth(350_px);
  dlg->SetHeight(250_px);

  auto *org = new Gorgon::UI::Organizers::Flow();
  dlg->AttachOrganizer(*org);

  // 1. THE FIX: Pre-load current settings so the boxes aren't empty!
  ThemeSettings currentTheme = LoadSettings();
  std::string currentMode =
      (currentTheme.containerBack == Gorgon::Graphics::RGBA(0xffffffff))
          ? "Light"
          : "Dark";

  auto *lblFont = new Gorgon::Widgets::Label("Font Size (px):");
  auto *txtFont = new Gorgon::Widgets::Inputbox<std::string>(
      std::to_string(currentTheme.fontSize));
  txtFont->SetWidth(90_perc);

  dlg->Add(*lblFont);
  dlg->Add(*txtFont);
  *org << *lblFont << org->Break << *txtFont << org->Break;

  auto *lblColor = new Gorgon::Widgets::Label("Color Mode (Dark/Light):");
  auto *txtColor = new Gorgon::Widgets::Inputbox<std::string>(currentMode);
  txtColor->SetWidth(90_perc);

  dlg->Add(*lblColor);
  dlg->Add(*txtColor);
  *org << *lblColor << org->Break << *txtColor << org->Break;

  auto *btnApply = new Gorgon::Widgets::Button("SAVE & RESTART");
  btnApply->SetWidth(200_px);
  btnApply->SetHeight(40_px);

  // 2. THE FIX: We MUST capture txtFont and txtColor in the lambda!
  btnApply->ClickEvent.Register([dlg, this, txtFont, txtColor]() {
    // --- 3. THE FIX: A much better looking Restart Warning UI ---
    auto *warnDlg = new Gorgon::Widgets::DialogWindow("RESTART REQUIRED");
    warnDlg->SetWidth(350_px);
    warnDlg->SetHeight(180_px);

    auto *warnOrg = new Gorgon::UI::Organizers::Flow();
    warnDlg->AttachOrganizer(*warnOrg);

    auto *warnLbl =
        new Gorgon::Widgets::Label("Visual changes require a restart.\nDo you "
                                   "want to apply and exit now?");
    warnLbl->SetHeight(60_px);
    warnLbl->SetWidth(100_perc);

    auto *btnConfirm = new Gorgon::Widgets::Button("YES, RESTART");
    btnConfirm->SetWidth(150_px);
    btnConfirm->SetHeight(40_px);

    auto *btnCancel = new Gorgon::Widgets::Button("CANCEL");
    btnCancel->SetWidth(150_px);
    btnCancel->SetHeight(40_px);

    // --- 4. THE FIX: Actually writing to settings.txt! ---
    btnConfirm->ClickEvent.Register([txtFont, txtColor]() {
      std::ofstream outFile("settings.txt");
      if (outFile.is_open()) {
        outFile << "fontSize=" << txtFont->GetText() << "\n";

        std::string mode = txtColor->GetText();
        if (mode == "Light" || mode == "light") {
          outFile << "containerBack=ffffffff\n"; // White
        } else {
          outFile << "containerBack=ff222222\n"; // Dark Grey
        }
        outFile.close();
      }

      std::cout << "[SYSTEM] Settings saved! Exiting application..."
                << std::endl;

      // This safely kills the C++ app so you can boot it back up with new
      // settings
      exit(0);
    });

    // Cancel just closes the warning popup
    btnCancel->ClickEvent.Register([warnDlg]() { warnDlg->Close(); });

    warnDlg->Add(*warnLbl);
    warnDlg->Add(*btnConfirm);
    warnDlg->Add(*btnCancel);

    // Layout the text, break to a new line, then put buttons side-by-side
    *warnOrg << *warnLbl << warnOrg->Break << *btnConfirm << *btnCancel;

    this->window.Add(*warnDlg);
    warnDlg->Center();
    warnDlg->Show();
  });

  dlg->Add(*btnApply);
  *org << *btnApply;

  this->window.Add(*dlg);
  dlg->Center();
  dlg->Show();
}

void Application::buildHUD() {
  cameraFeed.SetWidth(100_perc);
  cameraFeed.SetHeight(100_perc);
  cameraFeed.GetLayer().Add(cameraLayer);
  cameraFeed.GetLayer().Add(modelLayer);
  bottomContentPanel.Add(cameraFeed);

  if (!roverManifest.contains("components"))
    return;

  int componentIndex = 0;

  // THE FIX: An independent tracker just for the thumb controls!
  int thumbControllerCount = 0;

  for (const auto &component : roverManifest["components"]) {
    std::string compName = component.value("name", "Unknown Device");
    auto *cardPanel = new Gorgon::Widgets::DialogWindow(compName);
    cardPanel->AllowMovement(true);
    cardPanel->SetWidth(25_perc);
    cardPanel->EnableScroll(false, false);

    auto *cardOrganizer = new Gorgon::UI::Organizers::Flow();
    cardPanel->AttachOrganizer(*cardOrganizer);

    std::vector<Gorgon::Widgets::Label *> telemetryLabels;
    int calculatedCardHeight = 40;

    // --- TELEMETRY LABELS ---
    if (component.contains("telemetry")) {
      for (const auto &tel : component["telemetry"]) {
        auto *lblTel = new Gorgon::Widgets::Label(tel.get<std::string>() +
                                                  ": [Waiting...]");
        lblTel->SetHeight(30_px);
        lblTel->SetWidth(100_perc);
        cardPanel->Add(*lblTel);
        *cardOrganizer << *lblTel << cardOrganizer->Break;

        telemetryLabels.push_back(lblTel);
        calculatedCardHeight += 35;
      }
    }

    // --- ACTION WIDGETS ---

    cardPanel->ResizeInterior(
        Gorgon::UI::Pixels(250, calculatedCardHeight + 10));
    window.Add(*cardPanel);
    cardPanel->Hide();

    auto *btnLaunch = new Gorgon::Widgets::Button(compName);
    btnLaunch->SetWidth(11_perc);
    btnLaunch->SetHeight(10_perc);
    btnLaunch->ClickEvent.Register([cardPanel]() { cardPanel->Show(); });
    window.Add(*btnLaunch);

    // --- THE FIX: The Safe Layout Math ---
    // Instead of spreading across the whole screen, we squeeze them into the
    // middle. Starts at 15%, and adds 15% for each button. Component 0: 15% |
    // Component 1: 30% | Component 2: 45% | Component 3: 60%
    auto xPosPerc = 15 + (componentIndex * 15);
    auto xPos = operator""_perc(static_cast<unsigned long long>(xPosPerc));

    btnLaunch->Move(xPos, 85_perc);
    cardPanel->Move(xPos, 60_perc);

    componentIndex++;
  }
}

void Application::applyControlMode() {
  if (isJoystickMode) {
    if (refToggleModeBtn)
      refToggleModeBtn->Text = "MODE: JOY";
    for (auto *dpad : dynamicDPads)
      dpad->Hide();
    for (auto *joy : dynamicJoysticks)
      joy->Show();
  } else {
    if (refToggleModeBtn)
      refToggleModeBtn->Text = "MODE: D-PAD";
    for (auto *joy : dynamicJoysticks)
      joy->Hide();
    for (auto *dpad : dynamicDPads)
      dpad->Show();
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
    cameraPixels[i + 0] = noise;
    cameraPixels[i + 1] = noise;
    cameraPixels[i + 2] = noise;
    cameraPixels[i + 3] = 255;
  }
  cameraBitmap.Assign(cameraPixels.data(), {camW, camH},
                      Gorgon::Graphics::ColorMode::RGBA);
  cameraBitmap.Prepare();

  cameraLayer.Clear();
  cameraBitmap.Draw(cameraLayer, 750, 0);
}

void Application::buildSettingsMenu() {
  settingsModal.AllowMovement(true);
  settingsModal.ShowCloseButton();
  settingsModal.SetWidth(500_px);
  settingsModal.SetHeight(300_px);

  lblControlSize.Text = "Select the Controller Size:";
  lblControlSize.SetWidth(400_px);
  lblControlSize.SetHeight(40_px);
  lblControlSize.Move(30_px, 30_px);

  btnSizeSmall.Text = "Small";
  btnSizeNormal.Text = "Normal";
  btnSizeLarge.Text = "Large";

  auto btnW = 120_px;
  auto btnH = 60_px;
  btnSizeSmall.SetWidth(btnW);
  btnSizeSmall.SetHeight(btnH);
  btnSizeNormal.SetWidth(btnW);
  btnSizeNormal.SetHeight(btnH);
  btnSizeLarge.SetWidth(btnW);
  btnSizeLarge.SetHeight(btnH);

  btnSizeSmall.Move(30_px, 120_px);
  btnSizeNormal.Move(180_px, 120_px);
  btnSizeLarge.Move(330_px, 120_px);

  btnSizeSmall.ClickEvent.Register(
      [this]() { this->updateControlSizes(0.7f); });
  btnSizeNormal.ClickEvent.Register(
      [this]() { this->updateControlSizes(1.0f); });
  btnSizeLarge.ClickEvent.Register(
      [this]() { this->updateControlSizes(1.3f); });

  settingsModal.Add(lblControlSize);
  settingsModal.Add(btnSizeSmall);
  settingsModal.Add(btnSizeNormal);
  settingsModal.Add(btnSizeLarge);

  window.Add(settingsModal);
  settingsModal.Center();
  settingsModal.Hide();
}

void Application::updateControlSizes(float scaleMultiplier) {
  this->currentControlScale = scaleMultiplier;

  int newSize = static_cast<int>(320 * scaleMultiplier);
  int diffX = (newSize - 320) / 2;
  int diffY = diffX;

  if (scaleMultiplier > 1.0f) {
    diffY += 40;
  }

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

  for (size_t i = 0; i < dynamicDPads.size(); ++i) {
    dynamicDPads[i]->SetWidth(safeSize);
    dynamicDPads[i]->SetHeight(safeSize);
    dynamicJoysticks[i]->SetWidth(safeSize);
    dynamicJoysticks[i]->SetHeight(safeSize);

    if (i == 0) {
      dynamicDPads[i]->Move(safeLeftX, safeY);
      dynamicJoysticks[i]->Move(safeLeftX, safeY);
    } else {
      dynamicDPads[i]->Move(safeRightX, safeY);
      dynamicJoysticks[i]->Move(safeRightX, safeY);
    }
  }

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
  btnConnect.Move(200_px, 280_px);

  btnConnect.ClickEvent.Register([this]() {
    auto ip = "192.168.12.53";
    std::cout << "[SYSTEM] Attempting to connect to " << ip << "..."
              << std::endl;

    // NEW v0.2 CONNECTION SEQUENCE TIED TO THE BUTTON
    if (this->opxSession.connectWiFi(ip, 4000)) {
      std::cout << "[SYSTEM] Connected via WiFi! Discovering devices...\n";

      // Wait for the ESP32 to announce itself, then ping downstream devices
      std::this_thread::sleep_for(std::chrono::milliseconds(500));
      this->opxSession.discover();

      // Initialize registry and fetch any saved settings
      this->opxSession.registry().initialize();
      this->opxSession.getAllSettings();

      // Close the modal and update UI state
      this->connectionModal.Hide();
      btnConnect.ClickEvent.Register([this]() {
        // this->isConnected = true;
        // this->updateTelemetryText();
        // this->connectionModal.Hide();
        auto ip = "192.168.12.59";

        std::cout << "[SYSTEM] Attempting to connect to " << ip << "..."
                  << std::endl;

        if (this->opxSession.connectWiFi(ip, 9000)) {
          std::cout << "Connected!\n";
          this->opxSession.registry().initialize();
          this->connectionModal.Hide();
          this->isConnected = true;

        } else {
          std::cerr << "Failed to connect to Rover!\n";
        }
      });
      this->isConnected = true;
    } else {
      std::cerr << "[SYSTEM] Failed to connect to Rover!\n";
    }
  });

  connectionModal.Add(lblStatus);
  connectionModal.Add(lblDeviceList);
  connectionModal.Add(btnConnect);

  window.Add(connectionModal);
  connectionModal.Center();
}

void Application::dispatchCommand(const std::string &cmd,
                                  const std::vector<std::string> &args) {
  // We safely request the device controllers as shown in the docs
  auto &esp = this->opxSession.getDevice<EspController>();
  // auto& indicator = this->opxSession.getDevice<IndicatorBoardController>();
  // auto& drive = this->opxSession.getDevice<DriveController>(); // Example

  if (cmd == "SYS_LIGHTS") {
    if (!args.empty() && args[0] == "1")
      esp.turnonBuiltinLed();
    else
      esp.turnoffBuiltinLed();
  } else if (cmd == "LCD_PRINT" && !args.empty()) {
    // indicator.oledPrintStr(0, 0, args[0]);
    // indicator.oledRefresh();
  } else if (cmd == "DRIVE_ANALOG" && args.size() >= 2) {
    float x = std::stof(args[0]);
    float y = std::stof(args[1]);
    // drive.setAnalogSpeed(x, y);
  }
  // Add your other specific hardware commands here...
  else {
    std::cout << "[WARNING] Unmapped command string: " << cmd << std::endl;
  }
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

void Application::ShowParameterDialog(
    const std::string &command, const json &params,
    std::function<void(const std::vector<std::string> &)> onExecute) {

  auto *dlg = new Gorgon::Widgets::DialogWindow("Enter Parameters");
  dlg->AllowMovement(true);
  dlg->SetCloseButtonVisibility(false);
  dlg->SetWidth(320_px);

  auto *dialogOrganizer = new Gorgon::UI::Organizers::Flow();
  dlg->AttachOrganizer(*dialogOrganizer);
  int requiredHeight = 150 + (params.size() * 65);
  dlg->SetHeight(operator""_px(
      static_cast<unsigned long long>(requiredHeight)));

  // CHANGE 1: We will store pName instead of pType so we can identify the
  // inputs later
  std::vector<std::pair<Gorgon::Widgets::Inputbox<std::string> *, std::string>>
      inputFields;

  // Load current settings just in case we need to populate default values
  ThemeSettings currentSettings = LoadSettings();

  for (const auto &param : params) {
    std::string pName = param["name"].get<std::string>();
    std::string pType = param["type"].get<std::string>();

    auto *lbl = new Gorgon::Widgets::Label();
    lbl->SetText(pName + " [" + pType + "]:");
    lbl->SetHeight(20_px);
    lbl->SetWidth(90_perc);

    // Optional: Pre-fill the input boxes if they are updating UI settings
    std::string defaultText = "";
    if (command == "UPDATE_UI_SETTINGS") {
      if (pName == "fontSize")
        defaultText = std::to_string(currentSettings.fontSize);
      // Note: For containerBack you might leave it blank to let them type a new
      // hex
    }

    auto *inputBox = new Gorgon::Widgets::Inputbox<std::string>(defaultText);
    inputBox->SetHeight(30_px);
    inputBox->SetWidth(90_perc);

    dlg->Add(*lbl);
    dlg->Add(*inputBox);
    *dialogOrganizer << *lbl << dialogOrganizer->Break << *inputBox
                     << dialogOrganizer->Break;

    // Push back pName so we know what this text box represents
    inputFields.push_back({inputBox, pName});
  }

  auto *spacer = new Gorgon::Widgets::Label();
  spacer->SetText("");
  spacer->SetHeight(10_px);
  spacer->SetWidth(100_perc);
  dlg->Add(*spacer);
  *dialogOrganizer << *spacer << dialogOrganizer->Break;

  auto *btnClose = new Gorgon::Widgets::Button("CANCEL / CLOSE");
  btnClose->SetWidth(200_px);
  btnClose->SetHeight(40_px);
  btnClose->ClickEvent.Register([dlg]() { dlg->Close(); });

  dlg->Add(*btnClose);
  *dialogOrganizer << *btnClose << dialogOrganizer->Break;

  auto *btnExecute = new Gorgon::Widgets::Button("EXECUTE COMMAND");
  btnExecute->SetWidth(200_px);
  btnExecute->SetHeight(40_px);

  btnExecute->ClickEvent.Register([dlg, command, inputFields, onExecute]() {
    // ====================================================================
    // CHANGE 2: INTERCEPT UI SETTINGS
    // ====================================================================
    if (command == "UPDATE_UI_SETTINGS") {
      ThemeSettings newSettings = LoadSettings();

      for (const auto &field : inputFields) {
        auto *inputBox = field.first;
        std::string pName = field.second;
        std::string userInput = inputBox->GetText();

        if (userInput.empty())
          continue; // Skip empty boxes

        try {
          if (pName == "fontSize") {
            newSettings.fontSize = std::stoi(userInput);
          } else if (pName == "containerBack") {
            newSettings.containerBack = ParseHex(userInput);
          }
        } catch (...) {
          // Ignore invalid input (like typing "hello" for font size)
        }
      }

      SaveSettings(newSettings);
      std::exit(0); // Exit so the user can restart and see new theme!
    }
    // ====================================================================
    // NORMAL NETWORK COMMAND BEHAVIOR
    // ====================================================================
    else {
      std::string finalNetworkString = command;
      std::vector<std::string> inputsToPassBack;

      for (const auto &field : inputFields) {
        Gorgon::Widgets::Inputbox<std::string> *inputBox = field.first;
        std::string userInput = inputBox->GetText();

        finalNetworkString += " " + userInput;
        inputsToPassBack.push_back(userInput);
      }

      std::cout << "[NETWORK] Sending: " << finalNetworkString << std::endl;

      if (onExecute) {
        onExecute(inputsToPassBack);
      }

      dlg->Close();
    }
  });

  dlg->Add(*btnExecute);
  *dialogOrganizer << *btnExecute;

  window.Add(*dlg);
  dlg->Center();
  dlg->Show();
}

void Application::buildDynamicDashboard() {
  if (!roverManifest.contains("components"))
    return;

  auto *dashboardOrganizer = new Gorgon::UI::Organizers::Flow();

  for (const auto &component : roverManifest["components"]) {
    std::string compName = component["name"].get<std::string>();

    // 1. Title Row
    auto *lblTitle = new Gorgon::Widgets::Label();
    lblTitle->SetText("--- " + compName + " ---");
    lblTitle->SetHeight(4_u);
    lblTitle->SetWidth(100_perc);

    // CRITICAL FIX: Add to Panel to render, Stream to Organizer to position
    bottomContentPanel.Add(*lblTitle);
    *dashboardOrganizer << *lblTitle << dashboardOrganizer->Break;

    // 2. Telemetry Rows
    for (const auto &tel : component["telemetry"]) {
      auto *lblTel = new Gorgon::Widgets::Label();
      lblTel->SetText(tel.get<std::string>() + ": [Waiting for data...]");
      lblTel->SetHeight(3_u);
      lblTel->SetWidth(100_perc);

      bottomContentPanel.Add(*lblTel);
      *dashboardOrganizer << *lblTel << dashboardOrganizer->Break;
    }

    // 3. Action Buttons
    for (const auto &action : component["actions"]) {
      std::string actName = action["name"].get<std::string>();
      std::string actCmd = action["command"].get<std::string>();
      json params = action.value("parameters", json::array());

      auto *btn = new Gorgon::Widgets::Button();
      btn->Text = actName;
      btn->SetWidth(150_px);
      btn->SetHeight(5_u);

      btn->ClickEvent.Register([this, actCmd, params]() {
        if (params.empty()) {
          std::cout << "[NETWORK] Sending: " << actCmd << std::endl;
        } else {
          this->ShowParameterDialog(actCmd, params);
        }
      });

      bottomContentPanel.Add(*btn);
      *dashboardOrganizer << *btn;
    }

    *dashboardOrganizer << dashboardOrganizer->Break;

    // 4. Spacer
    auto *spacer = new Gorgon::Widgets::Label();
    spacer->SetText(""); // Leave it blank!
    spacer->SetHeight(4_u);
    spacer->SetWidth(100_perc);

    // Add to panel to render, stream to organizer to position
    bottomContentPanel.Add(*spacer);
    *dashboardOrganizer << *spacer << dashboardOrganizer->Break;
  }

  bottomContentPanel.AttachOrganizer(*dashboardOrganizer);
}

bool Application::Quit() { return true; }