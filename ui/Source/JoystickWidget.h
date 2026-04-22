#pragma once
#include <Gorgon/Geometry/Point.h>
#include <Gorgon/Graphics/Bitmap.h>
#include <Gorgon/Graphics/Layer.h>
#include <Gorgon/Input/Layer.h>
#include <Gorgon/UI/Window.h>
#include <cmath>
#include <functional>

class JoystickWidget {
private:
  Gorgon::Graphics::Bitmap baseBmp;
  Gorgon::Graphics::Bitmap knobBmp;
  Gorgon::Input::Layer inputLayer;
  Gorgon::Graphics::Layer graphicsLayer;

  int radius;
  int knobRadius;
  bool isDragging = false;
  float knobOffsetX = 0;
  float knobOffsetY = 0;

  int screenX = -1000;
  int screenY = -1000;
  bool isVisible = false;

public:
  std::function<void(int, int)> OnValueChanged;

  void Initialize(Gorgon::UI::Window &window,
                  Gorgon::Graphics::Layer &parentGraphics, int size = 180) {
    this->radius = size / 2;
    this->knobRadius = size / 6;

    baseBmp.Resize(size, size, Gorgon::Graphics::ColorMode::RGBA);
    for (int x = 0; x < size; ++x) {
      for (int y = 0; y < size; ++y) {
        float dx = x - radius;
        float dy = y - radius;
        Gorgon::Geometry::Point p(x, y);
        if (dx * dx + dy * dy <= radius * radius) {
          baseBmp(p, 0) = 50;
          baseBmp(p, 1) = 50;
          baseBmp(p, 2) = 50;
          baseBmp(p, 3) = 150;
        } else {
          baseBmp(p, 3) = 0;
        }
      }
    }
    baseBmp.Prepare();

    int knobSize = knobRadius * 2;
    knobBmp.Resize(knobSize, knobSize, Gorgon::Graphics::ColorMode::RGBA);
    for (int x = 0; x < knobSize; ++x) {
      for (int y = 0; y < knobSize; ++y) {
        float dx = x - knobRadius;
        float dy = y - knobRadius;
        Gorgon::Geometry::Point p(x, y);
        if (dx * dx + dy * dy <= knobRadius * knobRadius) {
          knobBmp(p, 0) = 200;
          knobBmp(p, 1) = 200;
          knobBmp(p, 2) = 200;
          knobBmp(p, 3) = 255;
        } else {
          knobBmp(p, 3) = 0;
        }
      }
    }
    knobBmp.Prepare();

    // Attach safely without any UI backgrounds!
    parentGraphics.Add(graphicsLayer);
    window.Add(inputLayer);

    inputLayer.SetDown([this](auto &layer, auto pos, auto btn) {
      if (!this->isVisible)
        return;
      float dx = pos.X - this->screenX;
      float dy = pos.Y - this->screenY;
      if (dx * dx + dy * dy <= this->radius * this->radius) {
        this->isDragging = true;
        this->UpdateKnob(pos.X, pos.Y);
      }
    });

    inputLayer.SetMove([this](auto &layer, auto pos) {
      if (this->isDragging) {
        this->UpdateKnob(pos.X, pos.Y);
      }
    });

    inputLayer.SetUp([this](auto &layer, auto pos, auto btn) {
      if (this->isDragging) {
        this->isDragging = false;
        this->knobOffsetX = 0;
        this->knobOffsetY = 0;
        this->Redraw();
        if (OnValueChanged)
          OnValueChanged(0, 0);
      }
    });
  }

  void Move(int x, int y) {
    this->screenX = x;
    this->screenY = y;
    this->Redraw();
  }

  void Show() {
    this->isVisible = true;
    this->Redraw();
  }

  void Hide() {
    this->isVisible = false;
    this->graphicsLayer.Clear();
  }

  void UpdateKnob(float mouseX, float mouseY) {
    float dx = mouseX - screenX;
    float dy = mouseY - screenY;
    float distance = std::sqrt(dx * dx + dy * dy);

    float maxTravel = radius - knobRadius;
    if (distance > maxTravel) {
      dx = (dx / distance) * maxTravel;
      dy = (dy / distance) * maxTravel;
    }

    knobOffsetX = dx;
    knobOffsetY = dy;
    this->Redraw();

    if (OnValueChanged) {
      int valX = static_cast<int>((dx / maxTravel) * 100.0f);
      int valY = static_cast<int>((dy / maxTravel) * -100.0f);
      OnValueChanged(valX, valY);
    }
  }

  void Redraw() {
    graphicsLayer.Clear();
    if (!isVisible)
      return;
    baseBmp.Draw(graphicsLayer, screenX - radius, screenY - radius);
    knobBmp.Draw(graphicsLayer,
                 screenX - knobRadius + static_cast<int>(knobOffsetX),
                 screenY - knobRadius + static_cast<int>(knobOffsetY));
  }
};