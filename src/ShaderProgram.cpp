#include "ShaderProgram.h"

#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

ShaderProgram::ShaderProgram(const std::string& vertexPath, const std::string& fragmentPath) {
  load(vertexPath, fragmentPath);
}

ShaderProgram::~ShaderProgram() {
  destroy();
}

ShaderProgram::ShaderProgram(ShaderProgram&& other) noexcept : program_(other.program_) {
  other.program_ = 0;
}

ShaderProgram& ShaderProgram::operator=(ShaderProgram&& other) noexcept {
  if (this != &other) {
    destroy();
    program_ = other.program_;
    other.program_ = 0;
  }
  return *this;
}

void ShaderProgram::load(const std::string& vertexPath, const std::string& fragmentPath) {
  destroy();
  const std::string vertexSource = readTextFile(vertexPath);
  const std::string fragmentSource = readTextFile(fragmentPath);

  const GLuint vertexShader = compile(GL_VERTEX_SHADER, vertexSource, vertexPath);
  const GLuint fragmentShader = compile(GL_FRAGMENT_SHADER, fragmentSource, fragmentPath);

  program_ = glCreateProgram();
  glAttachShader(program_, vertexShader);
  glAttachShader(program_, fragmentShader);
  glLinkProgram(program_);

  GLint linked = GL_FALSE;
  glGetProgramiv(program_, GL_LINK_STATUS, &linked);
  if (linked != GL_TRUE) {
    GLint length = 0;
    glGetProgramiv(program_, GL_INFO_LOG_LENGTH, &length);
    std::vector<char> log(static_cast<std::size_t>(std::max(length, 1)));
    glGetProgramInfoLog(program_, length, nullptr, log.data());
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    const std::string message(log.data());
    destroy();
    throw std::runtime_error("Shader link failed:\n" + message);
  }

  glDetachShader(program_, vertexShader);
  glDetachShader(program_, fragmentShader);
  glDeleteShader(vertexShader);
  glDeleteShader(fragmentShader);
}

void ShaderProgram::use() const {
  glUseProgram(program_);
}

void ShaderProgram::setInt(const char* name, int value) const {
  glUniform1i(glGetUniformLocation(program_, name), value);
}

void ShaderProgram::setFloat(const char* name, float value) const {
  glUniform1f(glGetUniformLocation(program_, name), value);
}

void ShaderProgram::setVec2(const char* name, const glm::vec2& value) const {
  glUniform2fv(glGetUniformLocation(program_, name), 1, glm::value_ptr(value));
}

void ShaderProgram::setVec3(const char* name, const glm::vec3& value) const {
  glUniform3fv(glGetUniformLocation(program_, name), 1, glm::value_ptr(value));
}

void ShaderProgram::setMat4(const char* name, const glm::mat4& value) const {
  glUniformMatrix4fv(glGetUniformLocation(program_, name), 1, GL_FALSE, glm::value_ptr(value));
}

std::string ShaderProgram::readTextFile(const std::string& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    throw std::runtime_error("Could not open shader file: " + path);
  }
  std::ostringstream stream;
  stream << file.rdbuf();
  return stream.str();
}

GLuint ShaderProgram::compile(GLenum type, const std::string& source, const std::string& label) {
  const GLuint shader = glCreateShader(type);
  const char* sourcePointer = source.c_str();
  glShaderSource(shader, 1, &sourcePointer, nullptr);
  glCompileShader(shader);

  GLint compiled = GL_FALSE;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
  if (compiled != GL_TRUE) {
    GLint length = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
    std::vector<char> log(static_cast<std::size_t>(std::max(length, 1)));
    glGetShaderInfoLog(shader, length, nullptr, log.data());
    glDeleteShader(shader);
    throw std::runtime_error("Shader compile failed (" + label + "):\n" + std::string(log.data()));
  }
  return shader;
}

void ShaderProgram::destroy() {
  if (program_ != 0) {
    glDeleteProgram(program_);
    program_ = 0;
  }
}
