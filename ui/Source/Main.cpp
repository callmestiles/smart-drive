#include "Application.h"
#include "ThemeSetting.h"
#include <Gorgon/Graphics/Color.h>
#include <Gorgon/Main.h>
#include <Gorgon/UI.h>
#include <Gorgon/UI/Organizers/Flow.h>
#include <Gorgon/UI/Window.h>
#include <Gorgon/Widgets/Generator.h>

int main() {
  Gorgon::Initialize("Renegade Engine");

  // Changed to open in Fullscreen mode by default
  Gorgon::UI::Window window({2300, 1250}, "Rover Dashboard");

  Gorgon::Graphics::Initialize();
  ThemeSettings currentTheme = LoadSettings();
  ThemeColors theme = GetThemeColors(currentTheme.containerBack);

  auto &uigen = *new Gorgon::Widgets::SimpleGenerator;

  // 1. Containers (The main panels and window backgrounds)
  uigen.SetColor(Gorgon::Graphics::Color::Container,
                 {theme.textColor,                        // Text
                  theme.backgroundColor,                  // Background
                  Gorgon::Graphics::Color::Transparent}); // Border

  // 2. Regular Widgets (Buttons, Labels)
  uigen.SetColor(
      Gorgon::Graphics::Color::Regular,
      {theme.textColor, theme.backgroundColor,
       theme.textColor}); // Use text color for borders to maintain contrast

  // 3. Odd (Alternating rows or secondary panels)
  uigen.SetColor(Gorgon::Graphics::Color::Odd,
                 {Gorgon::Graphics::Color::Black,
                  {Gorgon::Graphics::Color::White,
                   Gorgon::Graphics::Color::LightGrey, 0.2f},
                  Gorgon::Graphics::Color::LightGrey});

  // 4. Disabled State
  uigen.SetColor(Gorgon::Graphics::Color::Disabled,
                 {{Gorgon::Graphics::Color::Black, 0.5f},
                  {Gorgon::Graphics::Color::LightGrey, 0.8f}});

  // 5. Hover State (When mouse is over a button)
  uigen.SetColor(Gorgon::Graphics::Color::Hover,
                 {Gorgon::Graphics::Color::Black,
                  Gorgon::Graphics::Color::LightGrey, // Slight darken on hover
                  Gorgon::Graphics::Color::LightBlue}); // Blue highlight border

  // 6. Links / Accents
  uigen.SetColor(
      Gorgon::Graphics::Color::Link,
      {Gorgon::Graphics::Color::Blue, Gorgon::Graphics::Color::Transparent});

  // 7. Edit Boxes (Text Inputs)
  uigen.SetColor(Gorgon::Graphics::Color::Edit,
                 {Gorgon::Graphics::Color::Black,
                  Gorgon::Graphics::Color::White,
                  Gorgon::Graphics::Color::LightBlue});

  // 8. Selection (Highlighting text or items)
  uigen.SetColor(
      Gorgon::Graphics::Color::Selection,
      {Gorgon::Graphics::Color::White, // Keep text white when highlighted
       {Gorgon::Graphics::Color::Blue, 0.7f},
       Gorgon::Graphics::Color::Transparent});

  // 9. Info Panels
  uigen.SetColor(
      Gorgon::Graphics::Color::Info,
      {Gorgon::Graphics::Color::Black, Gorgon::Graphics::Color::LightTan});

  // 10. Active Containers
  uigen.SetColor(
      Gorgon::Graphics::Color::ActiveContainer,
      {Gorgon::Graphics::Color::Black, Gorgon::Graphics::Color::White,
       Gorgon::Graphics::Color::Blue}); // Blue border for active windows

  // 11. Passive Containers
  uigen.SetColor(Gorgon::Graphics::Color::PassiveContiner,
                 {Gorgon::Graphics::Color::Black,
                  {Gorgon::Graphics::Color::White,
                   Gorgon::Graphics::Color::LightGrey, 0.1f},
                  Gorgon::Graphics::Color::Grey});

  // 12. Titles (Window headers)
  uigen.SetColor(
      Gorgon::Graphics::Color::Title,
      {Gorgon::Graphics::Color::Black, Gorgon::Graphics::Color::Transparent});

  // 13. Down State (When button is actively clicked)
  uigen.SetColor(Gorgon::Graphics::Color::Down,
                 {Gorgon::Graphics::Color::White, // Text turns white
                  Gorgon::Graphics::Color::Grey,  // BG turns dark grey
                  Gorgon::Graphics::Color::Black});

  // 14. Focus State (When a widget is tabbed into)
  uigen.SetColor(Gorgon::Graphics::Color::Focus,
                 {Gorgon::Graphics::Color::Black,
                  Gorgon::Graphics::Color::White,
                  {Gorgon::Graphics::Color::LightBlue, 0.8}});

  // 15. Active Elements
  uigen.SetColor(
      Gorgon::Graphics::Color::Active,
      {Gorgon::Graphics::Color::Black, Gorgon::Graphics::Color::LightGrey});

  // Fonts
  uigen.InitFonts(currentTheme.fontSize, "digNorm.TTF", "digNorm.TTF",
                  "digNorm.TTF", "digNorm.TTF", "digNorm.TTF", "digNorm.TTF",
                  "digNorm.TTF", "digNorm.TTF");

  Gorgon::UI::Initialize(uigen);

  Application app(window);
  window.AllowResize();

  window.ClosingEvent.Register([&app](bool &allow) { allow = app.Quit(); });

  while (!window.IsClosed()) {
    app.Update3DView();
    app.UpdateCameraView();
    Gorgon::NextFrame();
  }

  return 0;
}