#include "waterfallshader.h"

#include "framework/tools/assetsource.h"

#include <array>
#include <sstream>
#include <utility>

namespace
{
constexpr auto vertex_shader_path = "data/shaders/waterfall.vert";

/// \brief collects what sfml prints for as long as it lives
class SfmlErrorCapture
{
public:
   SfmlErrorCapture() : _previous_buffer(sf::err().rdbuf(_stream.rdbuf()))
   {
   }

   ~SfmlErrorCapture()
   {
      sf::err().rdbuf(_previous_buffer);
   }

   SfmlErrorCapture(const SfmlErrorCapture&) = delete;
   SfmlErrorCapture& operator=(const SfmlErrorCapture&) = delete;

   [[nodiscard]] std::string text() const
   {
      return _stream.str();
   }

private:
   std::ostringstream _stream;
   std::streambuf* _previous_buffer = nullptr;
};
}  // namespace

bool WaterfallShader::compile(const std::string& fragment_source)
{
   const auto vertex_source = AssetSource::readFile(vertex_shader_path);
   if (!vertex_source.has_value())
   {
      _compiler_output = std::string{"unable to read "} + vertex_shader_path;
      return false;
   }

   const SfmlErrorCapture error_capture;
   sf::Shader shader;
   if (!shader.loadFromMemory(vertex_source.value(), fragment_source))
   {
      _compiler_output = error_capture.text();
      return false;
   }

   _shader = std::move(shader);
   _source = fragment_source;
   _compiler_output.clear();
   _loaded = true;
   return true;
}

const std::string& WaterfallShader::compilerOutput() const
{
   return _compiler_output;
}

void WaterfallShader::draw(sf::RenderTarget& target, const Waterfall& waterfall, const sf::Texture& noise_texture, float time_s)
{
   if (!_loaded)
   {
      return;
   }

   // the compiler drops uniforms a shader declares but never reads, and sfml reports setting those
   const SfmlErrorCapture unused_uniform_reports;
   const auto is_declared = [this](const std::string& uniform_name) { return _source.contains(uniform_name + ";"); };

   if (is_declared("u_texture"))
   {
      _shader.setUniform("u_texture", noise_texture);
   }
   if (is_declared("u_time"))
   {
      _shader.setUniform("u_time", time_s + waterfall._time_offset);
   }
   if (is_declared("u_resolution"))
   {
      _shader.setUniform("u_resolution", waterfall._rect.size);
   }
   if (is_declared("u_uv_height"))
   {
      _shader.setUniform("u_uv_height", waterfall._uv_height);
   }

   // same vertices, texture coordinates and blending as the engine's ShaderLayer::draw
   const auto [x, y] = waterfall._rect.position;
   const auto [width, height] = waterfall._rect.size;
   const std::array quad{
      sf::Vertex{{x, y}, sf::Color::White, {0.0f, waterfall._uv_height}},
      sf::Vertex{{x, y + height}, sf::Color::White, {0.0f, 0.0f}},
      sf::Vertex{{x + width, y}, sf::Color::White, {waterfall._uv_width, waterfall._uv_height}},
      sf::Vertex{{x + width, y + height}, sf::Color::White, {waterfall._uv_width, 0.0f}}
   };

   sf::RenderStates states;
   states.shader = &_shader;
   states.blendMode = sf::BlendAlpha;
   target.draw(quad.data(), quad.size(), sf::PrimitiveType::TriangleStrip, states);
}
