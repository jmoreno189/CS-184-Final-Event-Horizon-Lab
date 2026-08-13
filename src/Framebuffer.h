#pragma once

#include <GL/glew.h>

class Framebuffer {
 public:
  Framebuffer(bool hdr, bool depth);
  ~Framebuffer();

  Framebuffer(const Framebuffer&) = delete;
  Framebuffer& operator=(const Framebuffer&) = delete;

  void resize(int width, int height);
  void bind() const;
  static void bindDefault();

  GLuint texture() const { return colorTexture_; }
  int width() const { return width_; }
  int height() const { return height_; }

 private:
  GLuint framebuffer_ = 0;
  GLuint colorTexture_ = 0;
  GLuint depthRenderbuffer_ = 0;
  int width_ = 1;
  int height_ = 1;
  bool hdr_ = false;
  bool depth_ = false;

  void allocateStorage();
};
