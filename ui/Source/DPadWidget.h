#pragma once
#include <Gorgon/CGI/Circle.h>
#include <Gorgon/Geometry/Point.h>
#include <Gorgon/Graphics/Bitmap.h>
#include <Gorgon/Graphics/Layer.h>
#include <Gorgon/Input/Layer.h>
#include <Gorgon/UI/Window.h>
#include <cmath>
#include <functional>

class DPadWidget {
public:
  // We now have 8 distinct buttons! (Fine = Inner, Coarse = Outer)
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

  int radius;
  Button currentBtn = Button::NONE;
  int screenX = -1000;
  int screenY = -1000;
  bool isVisible = false;

public:
  std::function<void(Button)> OnButtonChanged;

  void Initialize(Gorgon::UI::Window &window,
                  Gorgon::Graphics::Layer &parentGraphics, int size = 260) {
    this->radius = size / 2;

    padBmp.Resize(size, size, Gorgon::Graphics::ColorMode::RGBA);
    padBmp.Clear();

    // 1. Draw the smooth base circle using CGI
    Gorgon::CGI::Circle<16>(
        padBmp,
        Gorgon::Geometry::Pointf{static_cast<float>(radius),
                                 static_cast<float>(radius)},
        static_cast<float>(radius),
        Gorgon::CGI::SolidFill<>(Gorgon::Graphics::RGBA{80, 80, 80, 200}));

    // 2. Erase the gaps based on the sketch math
    float midRadius =
        radius * 0.55f; // Where the cut between inner and outer happens

    for (int x = 0; x < size; ++x) {
      for (int y = 0; y < size; ++y) {
        float dx = x - radius;
        float dy = y - radius;
        float distance = std::sqrt(dx * dx + dy * dy);

        // MATH 1: Square center cutout
        bool inSquareDeadzone = (std::abs(dx) <= 22 && std::abs(dy) <= 22);

        // MATH 2: Diagonal X-shaped cutouts
        bool isDiagonalGap = std::abs(std::abs(dx) - std::abs(dy)) <= 2;

        // MATH 3: The concentric ring cutout
        bool isConcentricGap = std::abs(distance - midRadius) <= 2;

        if (inSquareDeadzone || isDiagonalGap || isConcentricGap) {
          Gorgon::Geometry::Point p(x, y);
          padBmp(p, 3) = 0; // Set Alpha to 0 (Transparent)
        }
      }
    }
    padBmp.Prepare();

    parentGraphics.Add(graphicsLayer);
    window.Add(inputLayer);

    inputLayer.SetDown([this](auto &layer, auto pos, auto btn) {
      if (!this->isVisible)
        return;
      this->CalculateButton(pos.X - this->screenX, pos.Y - this->screenY);
    });

    inputLayer.SetMove([this](auto &layer, auto pos) {
      if (this->currentBtn != Button::NONE) {
        this->CalculateButton(pos.X - this->screenX, pos.Y - this->screenY);
      }
    });

    inputLayer.SetUp([this](auto &layer, auto pos, auto btn) {
      this->currentBtn = Button::NONE;
      if (OnButtonChanged)
        OnButtonChanged(Button::NONE);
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

  void CalculateButton(float dx, float dy) {
    float distance = std::sqrt(dx * dx + dy * dy);

    // If outside the circle or inside the square deadzone, cancel out
    if (distance > radius || (std::abs(dx) <= 22 && std::abs(dy) <= 22)) {
      if (currentBtn != Button::NONE) {
        currentBtn = Button::NONE;
        if (OnButtonChanged)
          OnButtonChanged(currentBtn);
      }
      return;
    }

    // Are we on the inner ring or the outer ring?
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
    if (!isVisible)
      return;
    padBmp.Draw(graphicsLayer, screenX - radius, screenY - radius);
  }
};