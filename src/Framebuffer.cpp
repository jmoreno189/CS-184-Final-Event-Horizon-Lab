#include "Framebuffer.h"

#include <algorithm>
#include <stdexcept>

Framebuffer::Framebuffer(bool hdr, bool depth) : hdr_(hdr), depth_(depth) {
  glGenFramebuffers(1, &framebuffer_);
  glGenTextures(1, &colorTexture_);
  if (depth_) {
    glGenRenderbuffers(1, &depthRenderbuffer_);
  }
  allocateStorage();
}

Framebuffer::~Framebuffer() {
  if (depthRenderbuffer_ != 0) {
    glDeleteRenderbuffers(1, &depthRenderbuffer_);
  }
  if (colorTexture_ != 0) {
    glDeleteTextures(1, &colorTexture_);
  }
  if (framebuffer_ != 0) {
    glDeleteFramebuffers(1, &framebuffer_);
  }
}

void Framebuffer::resize(int width, int height) {
  width = std::max(width, 1);
  height = std::max(height, 1);
  if (width == width_ && height == height_) {
    return;
  }
  width_ = width;
  height_ = height;
  allocateStorage();
}

void Framebuffer::bind() const {
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
  glViewport(0, 0, width_, height_);
}

void Framebuffer::bindDefault() {
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Framebuffer::allocateStorage() {
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);

  glBindTexture(GL_TEXTURE_2D, colorTexture_);
  const GLint internalFormat = hdr_ ? GL_RGBA16F : GL_RGBA8;
  const GLenum type = hdr_ ? GL_FLOAT : GL_UNSIGNED_BYTE;
  glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width_, height_, 0, GL_RGBA, type, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTexture_, 0);

  if (depth_) {
    glBindRenderbuffer(GL_RENDERBUFFER, depthRenderbuffer_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width_, height_);
    glFramebufferRenderbuffer(
        GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depthRenderbuffer_);
  }

  if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    throw std::runtime_error("Framebuffer is incomplete");
  }

  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
