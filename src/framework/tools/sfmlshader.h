#pragma once

#include "framework/tools/assetsource.h"

#include <SFML/Graphics.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

//! \brief Wraps sf::Shader so the VRSFML (WASM) vs. vanilla SFML3 (desktop) uniform API divide
//!        lives behind a single call site, mirroring the free-function shims in sfmlcompat.h.
namespace sfcompat
{

//! \brief owns an sf::Shader and presents a single uniform-setting API across both platforms.
//!
//! Vanilla SFML3 (desktop) sets uniforms by string name on every call. VRSFML (WASM) instead
//! requires a cached sf::Shader::UniformLocation obtained once from getUniformLocation() and is
//! not default-constructible (a shader only exists via the loadFromFile() factory). This wrapper
//! hides both differences: setUniform(name, value) reads the same on both platforms, and on
//! VRSFML the location for each name is looked up once and cached so per-frame calls stay cheap.
//! On desktop the call forwards straight to the string-based setUniform with no cache.
//!
//! setUniform() silently ignores a name the loaded shader does not declare, so callers may set
//! optional uniforms unconditionally without first checking whether the shader uses them.
//!
//! A uniform's *name* can still differ per platform: GLSL ES 3.00 (WASM) reserves "texture" as a
//! builtin, so a sampler called "texture" on desktop is usually "u_texture" in the WASM shader
//! source. Such names must still be selected per platform at the call site.
//!
//! The shader sources under data/shaders carry both flavours and pick between them with
//! `#if __VERSION__ >= 300`, not with `#ifdef GL_ES`. VRSFML prepends its own `#version` line to
//! every shader it compiles, and which one depends on the target: "300 es" on WASM, "430 core" on
//! the Switch. Only the WASM preamble defines GL_ES, so a GL_ES test sends the Switch down the
//! legacy branch, where gl_TexCoord, gl_FragColor and varying do not exist in a core profile and
//! nothing compiles. The version test covers both modern targets and still leaves desktop -- which
//! gets no preamble at all, so __VERSION__ is 110 -- on the legacy branch it has always used.
//! GL_ES cannot simply be defined for the Switch instead: GLSL reserves the GL_ prefix and the
//! driver rejects any attempt to define such a macro.
class Shader
{
public:
   Shader() = default;

   /// \brief loads a vertex + fragment shader pair from files.
   /// \return true on success.
   bool loadFromFile(const std::string& vertex_path, const std::string& fragment_path)
   {
#ifdef DECEPTUS_VRSFML
      return assign(sf::Shader::loadFromFile({.vertexPath = vertex_path, .fragmentPath = fragment_path}));
#else
      const auto vertex_source = AssetSource::readFile(vertex_path);
      const auto fragment_source = AssetSource::readFile(fragment_path);
      if (!vertex_source.has_value() || !fragment_source.has_value())
      {
         return false;
      }
      return _shader.loadFromMemory(*vertex_source, *fragment_source) && (_loaded = true);
#endif
   }

   /// \brief loads a fragment-only shader from a file.
   /// \return true on success.
   bool loadFromFragment(const std::string& fragment_path)
   {
#ifdef DECEPTUS_VRSFML
      return assign(sf::Shader::loadFromFile({.fragmentPath = fragment_path}));
#else
      const auto fragment_source = AssetSource::readFile(fragment_path);
      if (!fragment_source.has_value())
      {
         return false;
      }
      return _shader.loadFromMemory(*fragment_source, sf::Shader::Type::Fragment) && (_loaded = true);
#endif
   }

   /// \brief loads a vertex-only shader from a file.
   /// \return true on success.
   bool loadFromVertex(const std::string& vertex_path)
   {
#ifdef DECEPTUS_VRSFML
      return assign(sf::Shader::loadFromFile({.vertexPath = vertex_path}));
#else
      const auto vertex_source = AssetSource::readFile(vertex_path);
      if (!vertex_source.has_value())
      {
         return false;
      }
      return _shader.loadFromMemory(*vertex_source, sf::Shader::Type::Vertex) && (_loaded = true);
#endif
   }

   /// \brief returns whether a shader is currently loaded.
   bool isLoaded() const
   {
#ifdef DECEPTUS_VRSFML
      return _shader.has_value();
#else
      return _loaded;
#endif
   }

   /// \brief sets a uniform by name; on VRSFML the location is looked up once and cached.
   template <typename Value>
   void setUniform(std::string_view name, const Value& value)
   {
#ifdef DECEPTUS_VRSFML
      if (!_shader.has_value())
      {
         return;
      }
      const auto location = uniformLocation(name);
      if (location.has_value())
      {
         (void)_shader->setUniform(*location, value);
      }
#else
      _shader.setUniform(std::string{name}, value);
#endif
   }

   /// \brief sets the first elements of a uniform array by name.
   /// \param values elements to set, one of the sf::Glsl vector or matrix types.
   /// \param count number of elements, at most as many as the shader declares.
   template <typename Value>
   void setUniformArray(std::string_view name, const Value* values, std::size_t count)
   {
#ifdef DECEPTUS_VRSFML
      if (!_shader.has_value())
      {
         return;
      }
      const auto location = uniformLocation(name);
      if (location.has_value())
      {
         _shader->setUniformArray(*location, values, count);
      }
#else
      _shader.setUniformArray(std::string{name}, values, count);
#endif
   }

   /// \brief returns the underlying sf::Shader for binding into an sf::RenderStates.
   const sf::Shader& native() const
   {
#ifdef DECEPTUS_VRSFML
      return *_shader;
#else
      return _shader;
#endif
   }

private:
#ifdef DECEPTUS_VRSFML
   //! \brief transparent hasher so the location cache can be probed with a std::string_view key
   //!        without allocating a std::string on every lookup.
   struct StringViewHash
   {
      using is_transparent = void;
      std::size_t operator()(std::string_view text) const noexcept
      {
         return std::hash<std::string_view>{}(text);
      }
   };

   bool assign(sf::base::Optional<sf::Shader>&& loaded)
   {
      if (!loaded.hasValue())
      {
         return false;
      }
      _shader = std::move(*loaded);
      _uniform_locations.clear();
      return true;
   }

   std::optional<sf::Shader::UniformLocation> uniformLocation(std::string_view name)
   {
      const auto cached = _uniform_locations.find(name);
      if (cached != _uniform_locations.end())
      {
         return cached->second;
      }

      const std::string key{name};
      const auto looked_up = _shader->getUniformLocation(key.c_str());
      const std::optional<sf::Shader::UniformLocation> location =
         looked_up.hasValue() ? std::optional<sf::Shader::UniformLocation>{*looked_up} : std::nullopt;
      _uniform_locations.emplace(key, location);
      return location;
   }

   std::optional<sf::Shader> _shader;
   std::unordered_map<std::string, std::optional<sf::Shader::UniformLocation>, StringViewHash, std::equal_to<>> _uniform_locations;
#else
   sf::Shader _shader;
   bool _loaded{false};
#endif
};

}  // namespace sfcompat
