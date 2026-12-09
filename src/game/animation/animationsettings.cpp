#include "animationsettings.h"

void from_json(const nlohmann::json& j, AnimationSettings& settings)
{
   settings._frame_size = j.at("frame_size").get<std::array<int32_t, 2>>();
   settings._frame_offset = j.at("frame_offset").get<std::array<int32_t, 2>>();
   settings._origin = j.at("origin").get<std::array<float, 2>>();
   settings._texture_path = j.at("texture").get<std::string>();

   const auto frame_durations = j.at("frame_durations").get<std::vector<int32_t>>();
   for (const auto duration : frame_durations)
   {
      settings._frame_durations.push_back(sf::milliseconds(duration));
   }

   if (j.find("anchors") != j.end())
   {
      settings._anchors = j.at("anchors").get<std::map<std::string, std::vector<std::array<float, 2>>>>();
   }

   if (j.find("distance_per_frame") != j.end())
   {
      settings._distance_per_frame_m = j.at("distance_per_frame").get<float>();
   }

   settings.createFrames();
}

AnimationSettings::AnimationSettings(
   const std::array<int32_t, 2>& frameSize,
   const std::array<int32_t, 2>& frameOffset,
   const std::array<float, 2>& origin,
   const std::vector<sf::Time>& frameDurations,
   const std::filesystem::path& texturePath
)
    : _frame_size(frameSize), _frame_offset(frameOffset), _origin(origin), _frame_durations(frameDurations), _texture_path(texturePath)
{
}

void AnimationSettings::createFrames()
{
   _frames.clear();
   for (auto i = 0; i < _frame_durations.size(); i++)
   {
      _frames.emplace_back(sf::IntRect{{_frame_offset[0] + (i * _frame_size[0]), _frame_offset[1]}, {_frame_size[0], _frame_size[1]}});
   }
}

AnimationSettings::AnimationSettings(const AnimationSettings& other)
    : _frame_size(other._frame_size),
      _frame_offset(other._frame_offset),
      _origin(other._origin),
      _frame_durations(other._frame_durations),
      _texture_path(other._texture_path),
      _texture(other._texture),
      _normal_map(other._normal_map),
      _frames(other._frames),
      _anchors(other._anchors),
      _distance_per_frame_m(other._distance_per_frame_m)
{
}

void to_json(nlohmann::json& j, const AnimationSettings& settings)
{
   std::vector<int32_t> durations;
   std::transform(
      settings._frame_durations.begin(),
      settings._frame_durations.end(),
      std::back_inserter(durations),
      [](auto& duration) { return duration.asMilliseconds(); }
   );

   j = nlohmann::json{
      {"frame_size", settings._frame_size},
      {"frame_offset", settings._frame_offset},
      {"origin", settings._origin},
      {"texture", settings._texture_path.string()},
      {"frame_durations", durations}
   };

   if (!settings._anchors.empty())
   {
      j["anchors"] = settings._anchors;
   }

   if (settings._distance_per_frame_m > 0.0f)
   {
      j["distance_per_frame"] = settings._distance_per_frame_m;
   }
}
