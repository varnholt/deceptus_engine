#pragma once

#include <SFML/Graphics/Texture.hpp>

#include <optional>
#include <string>
#include <vector>

#include "eyepositiondetection.h"
#include "imgui.h"
#include "widgets.h"

/// \brief detects the player's eyes and shows every cycle frame by frame with the head torch helmet
///        placed on it, so a changed sprite sheet can be checked before eye_positions.json is written
///
/// works on `data/sprites` below the directory the workbench was started from, the game directory
class EyePositionsPanel
{
public:
   EyePositionsPanel();

   void draw();

private:
   //! a cycle as the review shows it: its frames on the sheet, in playback order
   struct ReviewFrames
   {
      std::vector<sf::IntRect> _frame_rects;
      std::string _description;
   };

   void drawControls();
   void drawCycleList();
   void drawSelectedCycle();
   void drawFrame(int frame_index, const sf::IntRect& frame_rect, const ImVec2& cell_top_left, const ImVec2& cell_size);
   void detect();
   void write();
   void readStoredPositions();
   [[nodiscard]] std::optional<ReviewFrames> reviewFrames(const std::string& cycle_name) const;
   [[nodiscard]] bool differsFromStoredFile(const std::string& cycle_name) const;

   SpriteDataPaths _paths;
   bool _is_detected = false;  //!< detection runs on the first draw, as textures need the window's context
   std::optional<sf::Texture> _sprite_texture;
   AnimationCycles _cycles;
   EyeDetectionResult _detection;
   EyePositionTable _stored_positions;  //!< what eye_positions.json holds right now
   std::vector<std::string> _review_cycle_names;
   std::string _selected_cycle_name;
   int _zoom = 4;  //!< screen pixels per sprite pixel; small enough to fit a 72 px wide cycle on a laptop screen
   bool _show_helmet = true;
   StatusMessage _status;
};
