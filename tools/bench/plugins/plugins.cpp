#include "plugins.h"

#include "ambient_occlusion/ambientocclusionplugin.h"
#include "animation_editor/animationeditorplugin.h"
#include "audio_report/audioreportplugin.h"
#include "configuration/configurationplugin.h"
#include "cutscene_editor/cutsceneeditorplugin.h"
#include "eye_positions/eyepositionsplugin.h"
#include "flow_field/flowfieldplugin.h"
#include "level_checks/levelchecksplugin.h"
#include "level_patcher/levelpatcherplugin.h"
#include "level_selector/levelselectorplugin.h"
#include "menu_transitions/menutransitionsplugin.h"
#include "music_converter/musicconverterplugin.h"
#include "normal_map/normalmapplugin.h"
#include "play/playplugin.h"
#include "rasterize_layer/rasterizelayerplugin.h"
#include "release/releaseplugin.h"
#include "settings/settingsplugin.h"
#include "texture_packer/texturepackerplugin.h"
#include "translations/translationsplugin.h"

// the recording page captures with windows.graphics.capture and encodes with media foundation, and the
// update page downloads with winhttp; nothing comparable is linked on other systems, so they exist
// only on windows
#ifdef _WIN32
#include "recording/recordingplugin.h"
#include "update/updateplugin.h"
#endif

std::vector<std::unique_ptr<Plugin>> createPlugins(const PluginServices& services)
{
   // the navigation groups adjacent plugins of one category, so keep each category together
   std::vector<std::unique_ptr<Plugin>> plugins;

   // run
   plugins.push_back(std::make_unique<PlayPlugin>(services._game_session));
#ifdef _WIN32
   plugins.push_back(std::make_unique<RecordingPlugin>(services._game_session, services._output));
#endif

   // levels
   plugins.push_back(std::make_unique<LevelChecksPlugin>(services._game_session));
   plugins.push_back(std::make_unique<LevelPatcherPlugin>());
   plugins.push_back(std::make_unique<LevelSelectorPlugin>());

   // configuration
   plugins.push_back(std::make_unique<ConfigurationPlugin>(services._game_session, services._output));
   plugins.push_back(std::make_unique<MenuTransitionsPlugin>());

   // art
   plugins.push_back(std::make_unique<RasterizeLayerPlugin>());
   plugins.push_back(std::make_unique<AmbientOcclusionPlugin>());
   plugins.push_back(std::make_unique<TexturePackerPlugin>());
   plugins.push_back(std::make_unique<NormalMapPlugin>());
   plugins.push_back(std::make_unique<FlowFieldPlugin>());
   plugins.push_back(std::make_unique<AnimationEditorPlugin>());
   plugins.push_back(std::make_unique<EyePositionsPlugin>());
   plugins.push_back(std::make_unique<CutsceneEditorPlugin>());

   // audio
   plugins.push_back(std::make_unique<MusicConverterPlugin>(services._output));
   plugins.push_back(std::make_unique<AudioReportPlugin>(services._output));

   // ship
   plugins.push_back(std::make_unique<ReleasePlugin>(services._game_session));
#ifdef _WIN32
   plugins.push_back(std::make_unique<UpdatePlugin>(services._output));
#endif

   // localization
   plugins.push_back(std::make_unique<TranslationsPlugin>());

   // not listed: opened from the gear below the navigation
   plugins.push_back(std::make_unique<SettingsPlugin>(services._game_session));
   return plugins;
}
