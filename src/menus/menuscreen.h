#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "framework/image/layer.h"

/// \brief base class for PSD-driven menu screens with shared input and layer rendering behavior.
class MenuScreen
{
public:
   static const sf::Color color_label_normal;    //!< unselected menu item or label text
   static const sf::Color color_label_selected;  //!< selected menu item or label text
   static const sf::Color color_help_text;       //!< description / help line text
   /// \brief initializes the font reference from the shared getFont() instance.
   MenuScreen();

   /// \brief destroys the menu screen.
   virtual ~MenuScreen() = default;

   /// \brief updates per-frame screen logic.
   /// \param dt frame delta time.
   virtual void update(const sf::Time& dt);

   /// \brief draws all visible layers in stack order.
   /// \param window render target that receives layer sprites.
   /// \param states render states forwarded to layer drawing.
   virtual void draw(sf::RenderTarget& window, sf::RenderStates states);

   /// \brief hook called when the screen becomes active.
   virtual void showEvent();

   /// \brief hook called when the screen is hidden.
   virtual void hideEvent();

   /// \brief returns the PSD filename used when loading layer data.
   /// \return configured PSD path.
   const std::string& getFilename();

   /// \brief sets the PSD filename used by load().
   /// \param filename path to the menu PSD file.
   void setFilename(const std::string& filename);

   /// \brief loads image layers from the configured PSD file into the internal layer containers.
   void load();

   /// \brief hook invoked after PSD layers are loaded and registered.
   virtual void loadingFinished();

   /// \brief processes keyboard press input for the screen.
   /// \param key key that was pressed.
   virtual void keyboardKeyPressed(sf::Keyboard::Key key);

   /// \brief processes keyboard release input for the screen.
   /// \param key key that was released.
   virtual void keyboardKeyReleased(sf::Keyboard::Key key);

   /// \brief handles controller X input, defaulting to a synthetic keyboard D press.
   virtual void controllerButtonX();

   /// \brief handles controller Y input.
   virtual void controllerButtonY();

   /// \brief highlights what lies under the pointer, or moves the slider the left button holds.
   /// \param position pointer position in menu pixels.
   void mouseMoved(const sf::Vector2f& position);

   /// \brief clicks what lies under the pointer; the right button goes back, like escape.
   /// \param button mouse button that was pressed.
   /// \param position pointer position in menu pixels.
   void mouseButtonPressed(sf::Mouse::Button button, const sf::Vector2f& position);

   /// \brief lets go of a slider held with the left button.
   /// \param button mouse button that was released.
   void mouseButtonReleased(sf::Mouse::Button button);

   /// \brief turns the mouse wheel over what lies under the pointer, e.g. to nudge a slider.
   /// \param delta wheel movement; positive is away from the player.
   /// \param position pointer position in menu pixels.
   void mouseWheelScrolled(float delta, const sf::Vector2f& position);

   /// \brief reports whether a game controller is currently connected.
   /// \return true when the controller integration reports an active controller.
   bool isControllerUsed() const;

protected:
   /// \brief draws a screen title from the translation table, keeping the flourish under it.
   ///
   /// a title layer is the word and the ornament below it in one image. the rows above
   /// word_band_height_px are redrawn with the translated title, everything below them is kept.
   ///
   /// \param layer_name layer holding the title; nothing happens when the screen has no such layer.
   /// \param source_text english source text of the title.
   /// \param word_band_height_px rows of the layer image the word occupies.
   void setTitle(const std::string& layer_name, const std::string& source_text, int32_t word_band_height_px);

   //!< a screen title is the glyphs of the size the font was drawn at, at twice that size, not
   //!< glyphs of twice the size. see MenuLabel::measureWidth() on why
   static constexpr int32_t title_scale = 2;

   /// \brief draws a caption from the translation table and centers it where the artwork had it.
   ///
   /// unlike a title, a caption layer holds nothing but the word, so the whole layer is redrawn and
   /// then moved so the translation sits where the english one did.
   ///
   /// \param layer_name layer holding the caption; nothing happens when the screen has no such layer.
   /// \param source_text english source text of the caption.
   /// \param color color to draw it in.
   void setCaption(const std::string& layer_name, const std::string& source_text, const sf::Color& color);

   /// \brief a part of the screen the mouse can point at, and what it does there.
   struct PointerArea
   {
      sf::FloatRect _rect;                   //!< where the area is, in menu pixels
      std::function<void()> _highlight;      //!< the pointer is over it; may be empty
      std::function<void()> _choose;         //!< the left button was clicked on it; may be empty
      std::function<void(float)> _drag;      //!< the left button holds it, with the pointer's x in menu pixels; may be empty
      std::function<void(int32_t)> _scroll;  //!< the wheel turned over it by this many steps, positive is up; may be empty
   };

   /// \brief lists the parts of the screen the mouse can point at; a screen without mouse support lists none.
   /// \return the areas; where two overlap, the one listed first takes the pointer, e.g. a slider before its row.
   virtual std::vector<PointerArea> pointerAreas();

   /// \brief positions text so it is centered horizontally and vertically inside reference_rect.
   static void placeTextCentered(sf::Text& text, const sf::FloatRect& reference_rect);

   /// \brief positions text left-aligned at reference_rect.position.x, vertically centered.
   static void placeTextLeft(sf::Text& text, const sf::FloatRect& reference_rect);

   /// \brief positions text so its left edge sits button_text_x_offset pixels right of reference_rect's right edge, vertically centered.
   static void placeTextRightOf(sf::Text& text, const sf::FloatRect& reference_rect);

   static constexpr float button_text_x_offset = 8.0f;  //!< pixel gap between button sprite right edge and button label

   /// \brief positions deco_left flush against the left edge of reference_rect and deco_right flush against the right edge, both vertically
   /// centered.
   static void placeDecorators(sf::Sprite& deco_left, sf::Sprite& deco_right, const sf::FloatRect& reference_rect);

   /// \brief convenience overload that resolves deco_l and deco_r from the screen's own layer map.
   void placeDecorators(const sf::FloatRect& reference_rect);

   /// \brief returns a copy of base_rect shifted down by row_index * _row_stride.
   sf::FloatRect rowRect(const sf::FloatRect& base_rect, int32_t row_index) const;

   /// \brief returns the area the mouse can point at for a settings row: from its label to the right end of its bar, over the full row height.
   /// \param row_index the row, counted like rowRect() counts it from _row_label_base_rect.
   /// \param bar_rect the row's highlight bar, or any row's when they share one width; only its left and right edges are used.
   /// \return the rectangle in menu pixels.
   sf::FloatRect rowPointerRect(int32_t row_index, const sf::FloatRect& bar_rect) const;

   /// \brief returns the rectangle a slider's handle moves in, from value 0 to value 100.
   /// \param slider_layer the slider's handle layer.
   /// \return the rectangle in menu pixels.
   static sf::FloatRect sliderRect(const Layer& slider_layer);

   /// \brief returns the slider value under the pointer, with the handle's center on the pointer.
   /// \param slider_layer the slider's handle layer.
   /// \param pointer_x the pointer's x in menu pixels.
   /// \param step_size the value is rounded to whole steps of this size.
   /// \return the value, 0 to 100.
   static int32_t sliderValueUnderPointer(const Layer& slider_layer, float pointer_x, int32_t step_size);

   /// \brief returns the area the mouse can point at for a bottom button: its prompt image up to the right end of its label.
   /// \param button_name the button's layer name without the device suffix, e.g. "back" for back_pc_0 and back_xbox_0;
   ///        the keyboard or the controller image is used, whichever is shown.
   /// \param label the button's label, placed to the right of the image.
   /// \return the rectangle in menu pixels.
   sf::FloatRect buttonPointerRect(const std::string& button_name, const sf::Text& label) const;

   sf::FloatRect _row_label_base_rect;  //!< reference rect for the label column at row 0
   float _row_stride = 0.0f;            //!< vertical pixel distance between consecutive rows

   const sf::Font& _font;

   std::function<void(float)> _held_drag;  //!< the slider the left button holds, until it is let go

   std::string _filename;
   std::vector<std::shared_ptr<Layer>> _layer_stack;
   std::map<std::string, std::shared_ptr<Layer>> _layers;
};
