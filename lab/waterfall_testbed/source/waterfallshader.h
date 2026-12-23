#pragma once

#include <SFML/Graphics.hpp>

#include <string>

/// \brief one waterfall rectangle of a level with the settings the game draws it with
struct Waterfall
{
   std::string _id;            //!< object id in the tmx file
   sf::FloatRect _rect;        //!< position and size in level pixels
   float _pipe_top = 0.0f;     //!< where the water leaves the pipe, at or above the top of the rectangle
   float _uv_width = 1.0f;     //!< texture coordinate at the right border
   float _uv_height = 1.0f;    //!< texture coordinate at the top border
   float _time_offset = 0.0f;  //!< seconds added to the shader time
   int32_t _z = 0;             //!< depth the game draws the rectangle at
};

/// \brief a waterfall fragment shader compiled from text and drawn the way the game's shader quads are
class WaterfallShader
{
public:
   /// \brief compiles a fragment shader; the last working one stays in use when that fails
   /// \return true when the new text compiled
   bool compile(const std::string& fragment_source);

   //! compiler output of the last failed compile, empty after a successful one
   [[nodiscard]] const std::string& compilerOutput() const;

   /// \brief draws one waterfall; does nothing before the first successful compile
   void draw(sf::RenderTarget& target, const Waterfall& waterfall, const sf::Texture& noise_texture, float time_s);

private:
   sf::Shader _shader;
   std::string _source;  //!< fragment shader text the current shader was built from
   std::string _compiler_output;
   bool _loaded = false;
};
