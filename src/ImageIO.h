#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct FloatImage {
  int width = 0;
  int height = 0;
  std::vector<float> rgb;
};

namespace ImageIO {
FloatImage loadPfm(const std::string& path);
bool writePngRgba8(
    const std::string& path,
    int width,
    int height,
    const std::vector<std::uint8_t>& rgba,
    bool flipVertically,
    std::string* error = nullptr);
}
