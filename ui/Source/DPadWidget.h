#pragma once
#include <Gorgon/CGI/Circle.h> // <-- New CGI library!
#include <Gorgon/Geometry/Point.h>
#include <Gorgon/Graphics/Bitmap.h>
#include <Gorgon/Graphics/Layer.h>
#include <Gorgon/Input/Layer.h>
#include <Gorgon/UI/Window.h>
#include <cmath>
#include <functional>

class DPadWidget {
public:
  enum class Direction { NONE, UP, DOWN, LEFT, RIGHT };

private:
  Gorgon::Graphics::Bitmap padBmp;
  Gorgon::Input::Layer inputLayer;
  Gorgon::Graphics::Layer graphicsLayer;

  int radius;
  Direction currentDir = Direction::NONE;
  int screenX = -1000;
  int screenY = -1000;
  bool isVisible = false;

public:
  std::function<void(Direction)> OnDirectionChanged;

  void Initialize(Gorgon::UI::Window &window,
                  Gorgon::Graphics::Layer &parentGraphics, int size = 180) {
    this->radius = size / 2;

    padBmp.Resize(size, size, Gorgon::Graphics::ColorMode::RGBA);
    padBmp.Clear();
    Gorgon::CGI::Circle<16>(
        padBmp,
        Gorgon::Geometry::Pointf{static_cast<float>(radius),
                                 static_cast<float>(radius)},
        static_cast<float>(radius),
        Gorgon::CGI::SolidFill<>(Gorgon::Graphics::RGBA{80, 80, 80, 200}));
    for (int x = 0; x < size; ++x) {
      for (int y = 0; y < size; ++y) {
        float dx = x - radius;
        float dy = y - radius;

        if (std::abs(dx) <= 2 || std::abs(dy) <= 2) {
          Gorgon::Geometry::Point p(x, y);
          padBmp(p, 3) = 0;
        }
      }
    }
    padBmp.Prepare();

    parentGraphics.Add(graphicsLayer);
    window.Add(inputLayer);

    inputLayer.SetDown([this](auto &layer, auto pos, auto btn) {
      if (!this->isVisible)
        return;
      this->CalculateDirection(pos.X - this->screenX, pos.Y - this->screenY);
    });

    inputLayer.SetMove([this](auto &layer, auto pos) {
      if (this->currentDir != Direction::NONE) {
        this->CalculateDirection(pos.X - this->screenX, pos.Y - this->screenY);
      }
    });

    inputLayer.SetUp([this](auto &layer, auto pos, auto btn) {
      this->currentDir = Direction::NONE;
      if (OnDirectionChanged)
        OnDirectionChanged(Direction::NONE);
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

  void CalculateDirection(float dx, float dy) {
    if (dx * dx + dy * dy > radius * radius ||
        (std::abs(dx) < 10 && std::abs(dy) < 10)) {
      if (currentDir != Direction::NONE) {
        currentDir = Direction::NONE;
        if (OnDirectionChanged)
          OnDirectionChanged(currentDir);
      }
      return;
    }

    Direction newDir;
    if (std::abs(dx) > std::abs(dy)) {
      newDir = (dx > 0) ? Direction::RIGHT : Direction::LEFT;
    } else {
      newDir = (dy > 0) ? Direction::DOWN : Direction::UP;
    }

    if (newDir != currentDir) {
      currentDir = newDir;
      if (OnDirectionChanged)
        OnDirectionChanged(currentDir);
    }
  }

  void Redraw() {
    graphicsLayer.Clear();
    if (!isVisible)
      return;
    padBmp.Draw(graphicsLayer, screenX - radius, screenY - radius);
  }
};