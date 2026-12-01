#pragma once

#include <SFML/Graphics/Texture.hpp>

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "animationfile.h"
#include "animationplayback.h"
#include "widgets.h"

/// \brief pick an animation file, play its animations and edit their frames, origin and timing
///
/// works on the `data` directory next to where the workbench was started, the game directory,
/// since the texture paths inside the animation files are relative to it
class AnimationEditorPanel
{
public:
   AnimationEditorPanel();

   void draw();

private:
   void drawFileControls();
   void drawAnimationList();
   void drawPlaybackControls();
   void drawSettings();
   void drawFrameDurations(AnimationDefinition& definition);
   void drawPreview();

   void loadFile(const std::filesystem::path& path);
   void saveFile();
   void selectAnimation(std::size_t index);
   void selectAnimationWithCursorKeys();

   [[nodiscard]] AnimationDefinition* selectedAnimation();
   [[nodiscard]] const sf::Texture* texture(const std::string& texture_path);

   std::filesystem::path _data_directory;
   std::optional<std::vector<std::filesystem::path>> _animation_file_paths;  //!< found on first draw
   std::optional<AnimationFile> _animation_file;
   std::size_t _selected_animation = 0;
   bool _scroll_to_selected_animation = false;  //!< brings an animation chosen by key or reload into view
   AnimationPlayback _playback;
   bool _looped = false;
   bool _has_unsaved_changes = false;
   float _zoom;
   std::map<std::string, std::optional<sf::Texture>> _textures;  //!< by texture path; empty when it failed to load
   StatusMessage _status;
};
