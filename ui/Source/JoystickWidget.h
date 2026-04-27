#pragma once
#include <Gorgon/CGI/Circle.h>
#include <Gorgon/Geometry/Point.h>
#include <Gorgon/Graphics/Bitmap.h>
#include <Gorgon/Graphics/Layer.h>
#include <Gorgon/Input/Layer.h>
#include <Gorgon/UI/Widget.h>
#include <cmath>
#include <functional>

class JoystickWidget : public Gorgon::UI::Widget {
private:
  Gorgon::Graphics::Bitmap baseBmp;
  Gorgon::Graphics::Bitmap knobBmp;
  Gorgon::Input::Layer inputLayer;
  Gorgon::Graphics::Layer graphicsLayer;

  int radius = 0;
  int knobRadius = 0;
  bool isDragging = false;
  float knobOffsetX = 0;
  float knobOffsetY = 0;

  Gorgon::Geometry::Point currentLoc = {0, 0};
  Gorgon::Geometry::Size currentSize = {0, 0};
  bool enabled = true;

public:
  std::function<void(int, int)> OnValueChanged;

  JoystickWidget() : Gorgon::UI::Widget({0, 0}) {
    inputLayer.SetDown([this](auto &layer, auto pos, auto btn) {
      if (!this->IsVisible())
        return;

      // Calculate exact center based on current widget location
      float centerX = this->currentLoc.X + this->radius;
      float centerY = this->currentLoc.Y + this->radius;

      float dx = pos.X - centerX;
      float dy = pos.Y - centerY;

      if (dx * dx + dy * dy <= this->radius * this->radius) {
        this->isDragging = true;
        this->UpdateKnob(pos.X, pos.Y);
      }
    });

    inputLayer.SetMove([this](auto &layer, auto pos) {
      if (!this->IsVisible())
        return;
      if (this->isDragging) {
        this->UpdateKnob(pos.X, pos.Y);
      }
    });

    inputLayer.SetUp([this](auto &layer, auto pos, auto btn) {
      if (!this->IsVisible())
        return;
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

  // ── GORGON CORE WIDGET OVERRIDES ──
  Gorgon::Geometry::Point GetCurrentLocation() const override {
    return currentLoc;
  }
  Gorgon::Geometry::Size GetCurrentSize() const override { return currentSize; }
  bool Activate() override { return false; }
  void SetEnabled(bool value) override { enabled = value; }
  bool IsEnabled() const override { return enabled; }

  void resize(const Gorgon::Geometry::Size &size) override {
    if (size.Width <= 0 || size.Height <= 0)
      return;
    if (currentSize.Width == size.Width && currentSize.Height == size.Height)
      return;

    currentSize = size;
    this->radius = size.Width / 2;
    this->knobRadius = size.Width / 6;

    int s = size.Width;

    // 1. Draw smooth base circle
    baseBmp.Resize(s, s, Gorgon::Graphics::ColorMode::RGBA);
    baseBmp.Clear();
    Gorgon::CGI::Circle<16>(
        baseBmp,
        Gorgon::Geometry::Pointf{static_cast<float>(radius),
                                 static_cast<float>(radius)},
        static_cast<float>(radius),
        Gorgon::CGI::SolidFill<>(Gorgon::Graphics::RGBA{50, 50, 50, 150}));
    baseBmp.Prepare();

    // 2. Draw smooth knob
    int knobS = knobRadius * 2;
    knobBmp.Resize(knobS, knobS, Gorgon::Graphics::ColorMode::RGBA);
    knobBmp.Clear();
    Gorgon::CGI::Circle<16>(
        knobBmp,
        Gorgon::Geometry::Pointf{static_cast<float>(knobRadius),
                                 static_cast<float>(knobRadius)},
        static_cast<float>(knobRadius),
        Gorgon::CGI::SolidFill<>(Gorgon::Graphics::RGBA{200, 200, 200, 255}));
    knobBmp.Prepare();

    Redraw();
  }

  void move(const Gorgon::Geometry::Point &value) override {
    currentLoc = value;
    Redraw();
  }

  // ── LAYER MANAGEMENT ──
  void addto(Gorgon::Layer &layer) override {
    layer.Add(graphicsLayer);
    layer.Add(inputLayer);
  }

  void removefrom(Gorgon::Layer &layer) override {
    layer.Remove(graphicsLayer);
    layer.Remove(inputLayer);
  }

  void setlayerorder(Gorgon::Layer &layer, int order) override {
    // Prevents the widget from hiding behind the camera feed
    graphicsLayer.PlaceBefore(order);
    inputLayer.PlaceBefore(order);
  }

private:
  void show() override {
    graphicsLayer.Show();
    inputLayer.Show();
    if (HasParent())
      boundschanged();
    Redraw();
  }

  void hide() override {
    graphicsLayer.Hide();
    inputLayer.Hide();
    if (HasParent())
      boundschanged();
    graphicsLayer.Clear();
  }

  // ── MATH & DRAWING ──
  void UpdateKnob(float mouseX, float mouseY) {
    float centerX = currentLoc.X + radius;
    float centerY = currentLoc.Y + radius;

    float dx = mouseX - centerX;
    float dy = mouseY - centerY;
    float distance = std::sqrt(dx * dx + dy * dy);

    float maxTravel = radius - knobRadius;
    if (distance > maxTravel) {
      dx = (dx / distance) * maxTravel;
      dy = (dy / distance) * maxTravel;
    }

    knobOffsetX = dx;
    knobOffsetY = dy;
    Redraw();

    if (OnValueChanged) {
      // Converts exact pixel offset into a clean -100 to 100 range
      int valX = static_cast<int>((dx / maxTravel) * 100.0f);
      int valY = static_cast<int>((dy / maxTravel) * -100.0f);
      OnValueChanged(valX, valY);
    }
  }

  void Redraw() {
    graphicsLayer.Clear();
    if (!IsVisible())
      return;

    // Draw exactly at the coordinates Gorgon provides
    baseBmp.Draw(graphicsLayer, currentLoc.X, currentLoc.Y);

    // Draw the knob from the center point + the drag offset
    knobBmp.Draw(
        graphicsLayer,
        currentLoc.X + radius - knobRadius + static_cast<int>(knobOffsetX),
        currentLoc.Y + radius - knobRadius + static_cast<int>(knobOffsetY));
  }
};