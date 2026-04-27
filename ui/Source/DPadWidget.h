#pragma once
#include <Gorgon/CGI/Circle.h>
#include <Gorgon/Geometry/Point.h>
#include <Gorgon/Graphics/Bitmap.h>
#include <Gorgon/Graphics/Layer.h>
#include <Gorgon/Input/Layer.h>
#include <Gorgon/UI/Widget.h>
#include <cmath>
#include <functional>

class DPadWidget : public Gorgon::UI::Widget {
public:
  enum class Button {
    NONE,
    UP_FINE,
    UP_COARSE,
    DOWN_FINE,
    DOWN_COARSE,
    LEFT_FINE,
    LEFT_COARSE,
    RIGHT_FINE,
    RIGHT_COARSE
  };

private:
  Gorgon::Graphics::Bitmap padBmp;
  Gorgon::Input::Layer inputLayer;
  Gorgon::Graphics::Layer graphicsLayer;

  int radius = 0;
  Button currentBtn = Button::NONE;
  Gorgon::Geometry::Point currentLoc = {0, 0};
  Gorgon::Geometry::Size currentSize = {0, 0};
  bool enabled = true;

public:
  std::function<void(Button)> OnButtonChanged;

  DPadWidget() : Gorgon::UI::Widget({0, 0}) {
    inputLayer.SetDown([this](auto &layer, auto pos, auto btn) {
      if (!this->IsVisible())
        return;
      this->CalculateButton(pos.X, pos.Y);
    });

    inputLayer.SetMove([this](auto &layer, auto pos) {
      if (!this->IsVisible())
        return;
      if (this->currentBtn != Button::NONE) {
        this->CalculateButton(pos.X, pos.Y);
      }
    });

    inputLayer.SetUp([this](auto &layer, auto pos, auto btn) {
      if (!this->IsVisible())
        return;
      this->currentBtn = Button::NONE;
      if (OnButtonChanged)
        OnButtonChanged(Button::NONE);
    });
  }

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

    int s = size.Width;
    padBmp.Resize(s, s, Gorgon::Graphics::ColorMode::RGBA);
    padBmp.Clear();

    Gorgon::CGI::Circle<16>(
        padBmp,
        Gorgon::Geometry::Pointf{static_cast<float>(radius),
                                 static_cast<float>(radius)},
        static_cast<float>(radius),
        Gorgon::CGI::SolidFill<>(Gorgon::Graphics::RGBA{80, 80, 80, 200}));

    float midRadius = radius * 0.55f;
    for (int x = 0; x < s; ++x) {
      for (int y = 0; y < s; ++y) {
        float dx = x - radius;
        float dy = y - radius;
        float distance = std::sqrt(dx * dx + dy * dy);

        bool inSquareDeadzone =
            (std::abs(dx) <= (s * 0.085f) && std::abs(dy) <= (s * 0.085f));
        bool isDiagonalGap = std::abs(std::abs(dx) - std::abs(dy)) <= 2;
        bool isConcentricGap = std::abs(distance - midRadius) <= 2;

        if (inSquareDeadzone || isDiagonalGap || isConcentricGap) {
          Gorgon::Geometry::Point p(x, y);
          padBmp(p, 3) = 0;
        }
      }
    }
    padBmp.Prepare();
    Redraw();
  }

  void move(const Gorgon::Geometry::Point &value) override {
    currentLoc = value;
    Redraw();
  }

  void addto(Gorgon::Layer &layer) override {
    layer.Add(graphicsLayer);
    layer.Add(inputLayer);
  }

  void removefrom(Gorgon::Layer &layer) override {
    layer.Remove(graphicsLayer);
    layer.Remove(inputLayer);
  }

  void setlayerorder(Gorgon::Layer &layer, int order) override {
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

  void CalculateButton(float x, float y) {
    // 1. Calculate the exact center of where the widget is currently sitting!
    float centerX = currentLoc.X + radius;
    float centerY = currentLoc.Y + radius;

    float dx = x - centerX;
    float dy = y - centerY;
    float distance = std::sqrt(dx * dx + dy * dy);

    if (distance > radius || (std::abs(dx) <= (radius * 0.17f) &&
                              std::abs(dy) <= (radius * 0.17f))) {
      if (currentBtn != Button::NONE) {
        currentBtn = Button::NONE;
        if (OnButtonChanged)
          OnButtonChanged(currentBtn);
      }
      return;
    }

    bool isCoarse = (distance > (radius * 0.55f));
    Button newBtn = Button::NONE;

    if (std::abs(dx) > std::abs(dy)) {
      if (dx > 0)
        newBtn = isCoarse ? Button::RIGHT_COARSE : Button::RIGHT_FINE;
      else
        newBtn = isCoarse ? Button::LEFT_COARSE : Button::LEFT_FINE;
    } else {
      if (dy > 0)
        newBtn = isCoarse ? Button::DOWN_COARSE : Button::DOWN_FINE;
      else
        newBtn = isCoarse ? Button::UP_COARSE : Button::UP_FINE;
    }

    if (newBtn != currentBtn) {
      currentBtn = newBtn;
      if (OnButtonChanged)
        OnButtonChanged(currentBtn);
    }
  }

  void Redraw() {
    graphicsLayer.Clear();
    if (!IsVisible())
      return;
    // 2. Draw the pixels exactly at the widget's location
    padBmp.Draw(graphicsLayer, currentLoc.X, currentLoc.Y);
  }
};