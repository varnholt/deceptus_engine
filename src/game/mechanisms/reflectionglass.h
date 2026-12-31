#pragma once

#include "game/mechanisms/reflection.h"

#include <string_view>

/// \brief an upright surface that shows a shifted reflection and streaks of light: a mirror or a glass pane.
class ReflectionGlass : public Reflection
{
public:
   enum class Kind
   {
      Mirror,  //!< hangs behind the characters and shows only them
      Pane,    //!< stands in front of the characters and shows the whole room
   };

   /// \brief what sets the kinds apart, and what a tiled object without properties gets.
   struct Look
   {
      sf::Color _tint;
      float _strength;
      sf::Vector2f _offset_px;  //!< how far the reflection is shifted
      float _sheen;             //!< strength of the streaks of light, from 0 to 1
   };

   /// \brief creates a surface from a tiled object.
   /// \param kind whether it is a mirror or a pane.
   ReflectionGlass(GameNode* parent, const GameDeserializeData& data, Kind kind);

   [[nodiscard]] std::string_view objectName() const override;

protected:
   void setSurfaceUniforms(sfcompat::Shader& shader, const sf::FloatRect& view_rect_px) override;

private:
   Kind _kind;
   sf::Vector2f _offset_px;
   float _sheen;
};
