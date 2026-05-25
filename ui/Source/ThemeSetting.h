#pragma once
#include <Gorgon/Graphics/Color.h>
#include <fstream>
#include <string>

struct ThemeSettings {
  int fontSize = 24;

  Gorgon::Graphics::RGBA containerBack = 0xffffffff;
};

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

inline Gorgon::Graphics::RGBA
GetContrastingTextColor(Gorgon::Graphics::RGBA bgColor) {
  float luminance = 0.299f * (bgColor.R / 255.0f) +
                    0.587f * (bgColor.G / 255.0f) +
                    0.114f * (bgColor.B / 255.0f);

  if (luminance < 128.0f) {
    return 0xffffffff; // White
  } else {
    return 0xff000000; // Black
  }
}

inline void SaveSettings(const ThemeSettings &s) {
  std::ofstream out("settings.txt");
  out << "fontSize=" << s.fontSize << "\n";
  out << "containerBack=" << std::hex << static_cast<uint32_t>(s.containerBack)
      << "\n";
}