#pragma once

#include <GL/glew.h>
#include <glm/glm.hpp>
#include <string>

class ShaderProgram {
 public:
  ShaderProgram() = default;
  ShaderProgram(const std::string& vertexPath, const std::string& fragmentPath);
  ~ShaderProgram();

  ShaderProgram(const ShaderProgram&) = delete;
  ShaderProgram& operator=(const ShaderProgram&) = delete;

  ShaderProgram(ShaderProgram&& other) noexcept;
  ShaderProgram& operator=(ShaderProgram&& other) noexcept;

  void load(const std::string& vertexPath, const std::string& fragmentPath);
  void use() const;
  GLuint id() const { return program_; }

  void setInt(const char* name, int value) const;
  void setFloat(const char* name, float value) const;
  void setVec2(const char* name, const glm::vec2& value) const;
  void setVec3(const char* name, const glm::vec3& value) const;
  void setMat4(const char* name, const glm::mat4& value) const;

 private:
  GLuint program_ = 0;

  static std::string readTextFile(const std::string& path);
  static GLuint compile(GLenum type, const std::string& source, const std::string& label);
  void destroy();
};
