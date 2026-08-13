#include "ImageIO.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace {
std::uint32_t crc32(const std::uint8_t* data, std::size_t size) {
  static std::array<std::uint32_t, 256> table = [] {
    std::array<std::uint32_t, 256> result{};
    for (std::uint32_t i = 0; i < 256; ++i) {
      std::uint32_t value = i;
      for (int bit = 0; bit < 8; ++bit) {
        value = (value & 1u) != 0u ? 0xEDB88320u ^ (value >> 1u) : value >> 1u;
      }
      result[i] = value;
    }
    return result;
  }();

  std::uint32_t value = 0xFFFFFFFFu;
  for (std::size_t i = 0; i < size; ++i) {
    value = table[(value ^ data[i]) & 0xFFu] ^ (value >> 8u);
  }
  return value ^ 0xFFFFFFFFu;
}

std::uint32_t adler32(const std::uint8_t* data, std::size_t size) {
  constexpr std::uint32_t modulus = 65521u;
  std::uint32_t a = 1u;
  std::uint32_t b = 0u;
  for (std::size_t i = 0; i < size; ++i) {
    a = (a + data[i]) % modulus;
    b = (b + a) % modulus;
  }
  return (b << 16u) | a;
}

void appendBe32(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
  bytes.push_back(static_cast<std::uint8_t>((value >> 24u) & 0xFFu));
  bytes.push_back(static_cast<std::uint8_t>((value >> 16u) & 0xFFu));
  bytes.push_back(static_cast<std::uint8_t>((value >> 8u) & 0xFFu));
  bytes.push_back(static_cast<std::uint8_t>(value & 0xFFu));
}

void appendChunk(
    std::vector<std::uint8_t>& png,
    const char type[4],
    const std::vector<std::uint8_t>& payload) {
  appendBe32(png, static_cast<std::uint32_t>(payload.size()));
  const std::size_t typeOffset = png.size();
  png.insert(png.end(), type, type + 4);
  png.insert(png.end(), payload.begin(), payload.end());
  appendBe32(png, crc32(png.data() + typeOffset, 4 + payload.size()));
}

bool hostLittleEndian() {
  return std::endian::native == std::endian::little;
}

float byteSwapFloat(float value) {
  std::uint32_t bits = std::bit_cast<std::uint32_t>(value);
  bits = ((bits & 0x000000FFu) << 24u) |
         ((bits & 0x0000FF00u) << 8u) |
         ((bits & 0x00FF0000u) >> 8u) |
         ((bits & 0xFF000000u) >> 24u);
  return std::bit_cast<float>(bits);
}
}  // namespace

FloatImage ImageIO::loadPfm(const std::string& path) {
  std::ifstream input(path, std::ios::binary);
  if (!input) {
    throw std::runtime_error("Could not open HDR environment map: " + path);
  }

  std::string magic;
  std::getline(input, magic);
  if (magic != "PF") {
    throw std::runtime_error("Expected RGB PFM image in " + path);
  }

  std::string dimensions;
  do {
    std::getline(input, dimensions);
  } while (!dimensions.empty() && dimensions.front() == '#');

  FloatImage image;
  std::istringstream dimensionsStream(dimensions);
  dimensionsStream >> image.width >> image.height;
  if (image.width <= 0 || image.height <= 0) {
    throw std::runtime_error("Invalid PFM dimensions in " + path);
  }

  std::string scaleLine;
  std::getline(input, scaleLine);
  const float scale = std::stof(scaleLine);
  const bool fileLittleEndian = scale < 0.0f;
  const float magnitude = std::abs(scale);

  const std::size_t count = static_cast<std::size_t>(image.width) *
                            static_cast<std::size_t>(image.height) * 3u;
  image.rgb.resize(count);
  input.read(
      reinterpret_cast<char*>(image.rgb.data()),
      static_cast<std::streamsize>(count * sizeof(float)));
  if (!input) {
    throw std::runtime_error("PFM data ended early in " + path);
  }

  if (fileLittleEndian != hostLittleEndian()) {
    for (float& value : image.rgb) {
      value = byteSwapFloat(value);
    }
  }
  if (magnitude != 1.0f) {
    for (float& value : image.rgb) {
      value *= magnitude;
    }
  }

  // PFM stores scanlines from bottom to top. OpenGL's conventional texture
  // origin is also bottom-left for our equirectangular lookup, so no flip is
  // required here.
  return image;
}

bool ImageIO::writePngRgba8(
    const std::string& path,
    int width,
    int height,
    const std::vector<std::uint8_t>& rgba,
    bool flipVertically,
    std::string* error) {
  try {
    if (width <= 0 || height <= 0) {
      throw std::runtime_error("PNG dimensions must be positive");
    }
    const std::size_t expected = static_cast<std::size_t>(width) *
                                 static_cast<std::size_t>(height) * 4u;
    if (rgba.size() != expected) {
      throw std::runtime_error("PNG pixel buffer has the wrong size");
    }

    std::vector<std::uint8_t> scanlines;
    scanlines.reserve(static_cast<std::size_t>(height) *
                      (1u + static_cast<std::size_t>(width) * 4u));
    for (int outputY = 0; outputY < height; ++outputY) {
      scanlines.push_back(0u);  // PNG filter type 0.
      const int sourceY = flipVertically ? height - 1 - outputY : outputY;
      const std::size_t offset = static_cast<std::size_t>(sourceY) *
                                 static_cast<std::size_t>(width) * 4u;
      scanlines.insert(
          scanlines.end(), rgba.begin() + static_cast<std::ptrdiff_t>(offset),
          rgba.begin() + static_cast<std::ptrdiff_t>(offset + static_cast<std::size_t>(width) * 4u));
    }

    // Zlib stream containing uncompressed DEFLATE blocks. This is deliberately
    // small, dependency-free, and standards-compliant; screenshots remain PNGs
    // even on a clean Windows build with no image libraries installed.
    std::vector<std::uint8_t> zlib;
    zlib.push_back(0x78u);
    zlib.push_back(0x01u);
    std::size_t cursor = 0;
    while (cursor < scanlines.size()) {
      const std::size_t blockSize = std::min<std::size_t>(65535u, scanlines.size() - cursor);
      const bool finalBlock = cursor + blockSize == scanlines.size();
      zlib.push_back(finalBlock ? 0x01u : 0x00u);
      const std::uint16_t length = static_cast<std::uint16_t>(blockSize);
      const std::uint16_t inverse = static_cast<std::uint16_t>(~length);
      zlib.push_back(static_cast<std::uint8_t>(length & 0xFFu));
      zlib.push_back(static_cast<std::uint8_t>((length >> 8u) & 0xFFu));
      zlib.push_back(static_cast<std::uint8_t>(inverse & 0xFFu));
      zlib.push_back(static_cast<std::uint8_t>((inverse >> 8u) & 0xFFu));
      zlib.insert(
          zlib.end(), scanlines.begin() + static_cast<std::ptrdiff_t>(cursor),
          scanlines.begin() + static_cast<std::ptrdiff_t>(cursor + blockSize));
      cursor += blockSize;
    }
    appendBe32(zlib, adler32(scanlines.data(), scanlines.size()));

    std::vector<std::uint8_t> png = {
        137u, 80u, 78u, 71u, 13u, 10u, 26u, 10u};
    std::vector<std::uint8_t> ihdr;
    appendBe32(ihdr, static_cast<std::uint32_t>(width));
    appendBe32(ihdr, static_cast<std::uint32_t>(height));
    ihdr.push_back(8u);   // bit depth
    ihdr.push_back(6u);   // RGBA
    ihdr.push_back(0u);   // compression
    ihdr.push_back(0u);   // filter
    ihdr.push_back(0u);   // no interlace
    appendChunk(png, "IHDR", ihdr);
    appendChunk(png, "IDAT", zlib);
    appendChunk(png, "IEND", {});

    const std::filesystem::path outputPath(path);
    if (outputPath.has_parent_path()) {
      std::filesystem::create_directories(outputPath.parent_path());
    }
    std::ofstream output(path, std::ios::binary);
    if (!output) {
      throw std::runtime_error("Could not create " + path);
    }
    output.write(reinterpret_cast<const char*>(png.data()),
                 static_cast<std::streamsize>(png.size()));
    if (!output) {
      throw std::runtime_error("Failed while writing " + path);
    }
    return true;
  } catch (const std::exception& exception) {
    if (error != nullptr) {
      *error = exception.what();
    }
    return false;
  }
}
