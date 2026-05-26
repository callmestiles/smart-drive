#pragma once
#include <Gorgon/Graphics/Color.h>
#include <fstream>
#include <string>

// Structure for loading/saving settings
struct ThemeSettings {
  int fontSize = 24;
  Gorgon::Graphics::RGBA containerBack = 0xffffffff;
};

// Structure to return both colors to the UI generator
struct ThemeColors {
  Gorgon::Graphics::RGBA textColor;
  Gorgon::Graphics::RGBA backgroundColor;
};

// --- Utilities ---

inline uint32_t ParseHex(const std::string &s) {
  try {
    return static_cast<uint32_t>(std::stoul(s, nullptr, 16));
  } catch (...) {
    return 0xffffffff;
  }
}

inline ThemeSettings LoadSettings() {
  ThemeSettings s;
  std::ifstream in("settings.txt");
  if (!in)
    return s;

  std::string line;
  while (std::getline(in, line)) {
    auto eq = line.find('=');
    if (eq == std::string::npos)
      continue;
    auto key = line.substr(0, eq);
    auto val = line.substr(eq + 1);

    if (key == "fontSize")
      s.fontSize = std::stoi(val);
    else if (key == "containerBack")
      s.containerBack = ParseHex(val);
  }
  return s;
}

inline void SaveSettings(const ThemeSettings &s) {
  std::ofstream out("settings.txt");
  out << "fontSize=" << s.fontSize << "\n";
  out << "containerBack=" << std::hex << static_cast<uint32_t>(s.containerBack)
      << "\n";
}

// --- Theme Logic ---

// Calculates luminance and returns a pair of colors (Text, Background)
inline ThemeColors GetThemeColors(Gorgon::Graphics::RGBA bgColor) {
  // Calculate relative luminance (Standard Rec. 601 coefficients)
  float luminance = 0.299f * (bgColor.R / 255.0f) +
                    0.587f * (bgColor.G / 255.0f) +
                    0.114f * (bgColor.B / 255.0f);

  // If luminance > 0.5, background is "bright", return Black text
  // If luminance <= 0.5, background is "dark", return White text
  if (luminance > 0.5f) {
    return {0xff000000, bgColor}; // Black text, original bg
  } else {
    return {0xffffffff, bgColor}; // White text, original bg
  }
}