#pragma once

#include <SFML/Graphics.hpp>

#include <expected>
#include <functional>
#include <memory>
#include <string>

/// \brief what reflecting surfaces show: a copy of the finished, lit picture and the characters on their own.
///
/// a render target cannot be read while it is drawn to, so the picture is copied. one copy per frame serves
/// all surfaces on the screen.
class ReflectionPicture
{
public:
   /// \brief draws the characters onto a transparent target of their own.
   using DrawCharacters = std::function<void(sf::RenderTarget&, const sf::RenderStates&)>;

   /// \brief copies the picture and draws the characters the way the view shows them.
   /// \param picture the lit picture; it is flushed, and can be drawn to again afterwards.
   /// \param view view the picture was drawn with.
   /// \param draw_characters draws everything that counts as a character.
   /// \return nothing, or why there is nothing to reflect this frame.
   [[nodiscard]] std::expected<void, std::string>
   capture(sf::RenderTexture& picture, const sf::View& view, const DrawCharacters& draw_characters);

   /// \brief returns the lit picture. only valid after a successful capture.
   [[nodiscard]] const sf::Texture& getPicture() const;

   /// \brief returns the characters, transparent everywhere else. only valid after a successful capture.
   [[nodiscard]] const sf::Texture& getCharacters() const;

private:
   /// \brief makes the textures match the size of the picture, which changes with the window.
   void resize(const sf::Vector2u& size);

   std::shared_ptr<sf::Texture> _picture;
   std::shared_ptr<sf::Texture> _characters;
   std::unique_ptr<sf::RenderTexture> _characters_target;
};
