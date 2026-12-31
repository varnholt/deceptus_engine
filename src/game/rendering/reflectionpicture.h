#pragma once

#include <SFML/Graphics.hpp>

#include <expected>
#include <memory>
#include <string>

/// \brief what reflecting surfaces show: a copy of the finished, lit picture and the characters on their own.
///
/// a render target cannot be read while it is drawn to, so the picture is copied. all surfaces share one copy per
/// frame, and it is only made when a surface asks for it.
class ReflectionPicture
{
public:
   /// \brief returns the picture all surfaces share. it is gone, and its textures with it, when the last surface is.
   [[nodiscard]] static std::shared_ptr<ReflectionPicture> getShared();

   /// \brief marks the picture as outdated, so the next capture makes a new one.
   void startFrame();

   /// \brief copies the picture and draws the characters the way the view shows them, unless this frame has that already.
   /// \param target render texture with the lit picture; it is flushed, and can be drawn to again afterwards.
   /// \param view view the picture was drawn with.
   /// \return nothing, or why there is nothing to reflect this frame.
   [[nodiscard]] std::expected<void, std::string> capture(sf::RenderTarget& target, const sf::View& view);

   /// \brief returns the lit picture. only valid after a successful capture.
   [[nodiscard]] const sf::Texture& getPicture() const;

   /// \brief returns the characters, transparent everywhere else. only valid after a successful capture.
   [[nodiscard]] const sf::Texture& getCharacters() const;

private:
   /// \brief makes the textures match the size of the picture, which changes with the window.
   void resize(const sf::Vector2u& size);

   bool _is_current{false};  //!< true when the textures show the frame being drawn
   std::shared_ptr<sf::Texture> _picture;
   std::shared_ptr<sf::Texture> _characters;
   std::unique_ptr<sf::RenderTexture> _characters_target;
};
