#pragma once

#include "menuscreen.h"

#include <array>
#include <functional>

/// \brief video settings screen for resolution, display mode, vsync, and brightness.
class MenuScreenVideo : public MenuScreen
{
public:
   /// \brief identifies configurable rows in the video settings screen.
   enum class Selection
   {
      Resolution = 0,
      DisplayMode = 1,
      VSync = 2,
      Brightness = 3,
      Scaling = 4,
      GpuPreference = 5,
      Count = 6
   };

   using FullscreenCallback = std::function<void(void)>;
   using VSyncCallback = std::function<void(void)>;
   using ScalingCallback = std::function<void(void)>;
   using ResolutionCallback = std::function<void(int32_t, int32_t)>;

   /// \brief initializes the video settings screen and supported resolution list.
   MenuScreenVideo();

   /// \brief routes navigation, adjustment, and cancel keys to video settings actions.
   /// \param key key that was pressed.
   void keyboardKeyPressed(sf::Keyboard::Key key) override;

   /// \brief caches brightness indicator layers after PSD loading.
   void loadingFinished() override;

   /// \brief draws PSD layers then the dynamic resolution text on top.
   /// \param window render target that receives layer sprites and text.
   /// \param states render states forwarded to drawing.
   void draw(sf::RenderTarget& window, sf::RenderStates states) override;

   /// \brief updates highlights, prompts, and value indicators for all video settings.
   void updateLayers();

   /// \brief moves selection to the previous video row with wrap-around.
   void up();

   /// \brief moves selection to the next video row with wrap-around.
   void down();

   /// \brief applies a row-specific setting change using the provided step direction.
   /// \param step signed step used for cycling options and brightness adjustments.
   void select(int32_t step);

   /// \brief returns to the options menu.
   void back();

   /// \brief installs the callback invoked when display mode toggles.
   /// \param callback function called after display mode changes.
   void setFullscreenCallback(FullscreenCallback callback);

   /// \brief installs the callback invoked when resolution changes.
   /// \param callback function called with new width and height.
   void setResolutionCallback(ResolutionCallback callback);

   /// \brief installs the callback invoked when vsync toggles.
   /// \param callback function called after vsync state changes.
   void setVSyncCallback(VSyncCallback callback);

   /// \brief installs the callback invoked when a scaling option toggles.
   /// \param callback function called after pixel precision or aspect preservation changes.
   void setScalingCallback(ScalingCallback callback);

   /// \brief selects a row, e.g. the one under the mouse pointer.
   /// \param selection the row to select.
   void highlight(Selection selection);

   Selection _selection = Selection::Resolution;

protected:
   std::vector<MenuPointerArea> pointerAreas() override;

private:
   /// \brief sets the brightness to what lies under the pointer on its slider, in whole steps.
   /// \param pointer_x the pointer's x in menu pixels.
   void dragBrightnessSlider(float pointer_x);

   /// \brief rebuilds the selectable resolution list so it contains the active resolution.
   void refreshVideoModes();

   /// \brief tells whether a row can be selected at all.
   /// \param selection the row in question.
   /// \return false for the GPU row on platforms that have no GPU preference to set.
   bool isRowAvailable(Selection selection) const;

   FullscreenCallback _fullscreen_callback;
   ResolutionCallback _resolution_callback;
   VSyncCallback _vsync_callback;
   ScalingCallback _scaling_callback;
   std::vector<std::array<int32_t, 2>> _base_video_modes;  //!< predefined modes that fit the desktop resolution
   std::vector<std::array<int32_t, 2>> _video_modes;       //!< base modes plus the active resolution if it is not one of them
   std::vector<std::shared_ptr<Layer>> _brightness_value_layers;

   std::unique_ptr<sf::Text> _resolution_text;  //!< dynamic "WxH" value, e.g. "1280x720"

   sf::FloatRect _row_help_base_rect;   //!< help text reference rect for row 0 (Resolution)
   sf::FloatRect _row_value_base_rect;  //!< value text reference rect; row 0 here is Display Mode (first row with a value)

   std::unique_ptr<sf::Text> _text_back_button;
   std::unique_ptr<sf::Text> _text_defaults_button;

   std::unique_ptr<sf::Text> _resolution_label;
   std::unique_ptr<sf::Text> _resolution_help_text;
   std::unique_ptr<sf::Text> _displaymode_label;
   std::unique_ptr<sf::Text> _displaymode_help_text;
   std::unique_ptr<sf::Text> _displaymode_value_text;
   std::unique_ptr<sf::Text> _vsync_label;
   std::unique_ptr<sf::Text> _vsync_help_text;
   std::unique_ptr<sf::Text> _vsync_value_text;
   std::unique_ptr<sf::Text> _brightness_label;
   std::unique_ptr<sf::Text> _brightness_help_text;
   std::unique_ptr<sf::Text> _scaling_label;
   std::unique_ptr<sf::Text> _scaling_help_text;
   std::unique_ptr<sf::Text> _scaling_value_text;
   std::unique_ptr<sf::Text> _gpu_label;
   std::unique_ptr<sf::Text> _gpu_help_text;
   std::unique_ptr<sf::Text> _gpu_value_text;
};
