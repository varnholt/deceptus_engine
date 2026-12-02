#include "filereferencecheck.h"

#include <algorithm>
#include <array>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <string_view>
#include <utility>

namespace
{
/// \brief a property whose value is a file name under a fixed directory of the game
struct PrefixedProperty
{
   std::string_view _property;
   std::string_view _directory;
};

/// \brief a property that resolves under its own directory on one layer only
struct LayerPrefixedProperty
{
   std::string_view _layer;
   std::string_view _property;
   std::string_view _directory;
};

constexpr std::array prefixed_properties{
   PrefixedProperty{"script", "data/scripts/enemies/"},
   PrefixedProperty{"sample", "data/sounds/"},
   PrefixedProperty{"sample_open", "data/sounds/"},
   PrefixedProperty{"sample_locked", "data/sounds/"},
   PrefixedProperty{"filename", "data/sounds/"},
};

// the same property means a different directory on these layers: static lights load their
// textures from data/light, so `topdown.png` looks missing when resolved like other textures
constexpr std::array layer_prefixed_properties{
   LayerPrefixedProperty{"static_lights", "texture", "data/light/"},
   LayerPrefixedProperty{"lights", "texture", "data/light/"},
};

constexpr std::array<std::string_view, 4> game_relative_properties{"texture", "flowfield_texture", "normal_map", "texture_normal"};

/// \brief one file named by the map, with where it should be on disk
struct FileReference
{
   std::string _kind;   //!< the property name, or `tileset`, `imagelayer`, `tsx image`
   std::string _value;  //!< as written in the file
   std::filesystem::path _resolved_path;
   FindingLocation _location;
};

/// \return the directory the property's value is relative to, or nothing for a property that names no file
std::optional<std::filesystem::path>
propertyBaseDirectory(std::string_view layer, std::string_view property, const std::filesystem::path& game_directory)
{
   for (const auto& layer_prefixed : layer_prefixed_properties)
   {
      if ((layer_prefixed._layer == layer) && (layer_prefixed._property == property))
      {
         return game_directory / layer_prefixed._directory;
      }
   }

   for (const auto& prefixed : prefixed_properties)
   {
      if (prefixed._property == property)
      {
         return game_directory / prefixed._directory;
      }
   }

   if (std::ranges::find(game_relative_properties, property) != game_relative_properties.end())
   {
      return game_directory;
   }

   return std::nullopt;
}

void collectPropertyReferences(const XmlFile& map_file, const std::filesystem::path& game_directory, std::vector<FileReference>& references)
{
   for (const auto* object_group : findDescendants(*map_file._document, "objectgroup"))
   {
      const auto layer = attributeText(*object_group, "name");
      for (const auto* map_object : findDescendants(*object_group, "object"))
      {
         const auto description =
            std::format("layer \"{}\" id {} name \"{}\"", layer, attributeText(*map_object, "id"), attributeText(*map_object, "name"));

         for (const auto* property : findDescendants(*map_object, "property"))
         {
            const auto property_name = attributeText(*property, "name");
            const auto value = attributeText(*property, "value");
            const auto base_directory = propertyBaseDirectory(layer, property_name, game_directory);
            if (value.empty() || !base_directory.has_value())
            {
               continue;
            }

            references.push_back(
               {property_name, value, *base_directory / pathFromUtf8(value), {map_file._path, map_object->GetLineNum(), description}}
            );
         }
      }
   }
}

void collectLayerSourceReferences(const XmlFile& map_file, std::vector<FileReference>& references)
{
   const auto map_directory = map_file._path.parent_path();

   for (const auto* tileset : findDescendants(*map_file._document, "tileset"))
   {
      const auto source = attributeText(*tileset, "source");
      if (!source.empty())
      {
         references.push_back(
            {"tileset", source, map_directory / pathFromUtf8(source), {map_file._path, tileset->GetLineNum(), "tileset"}}
         );
      }
   }

   for (const auto* image_layer : findDescendants(*map_file._document, "imagelayer"))
   {
      const auto* image = image_layer->FirstChildElement("image");
      const auto source = (image != nullptr) ? attributeText(*image, "source") : std::string{};
      if (!source.empty())
      {
         references.push_back(
            {"imagelayer",
             source,
             map_directory / pathFromUtf8(source),
             {map_file._path, image->GetLineNum(), std::format("imagelayer \"{}\"", attributeText(*image_layer, "name"))}}
         );
      }
   }
}

/// \brief the images inside each external tileset, which resolve relative to the tileset itself
/// \return the tilesets that exist but cannot be read
std::vector<LevelCheckFinding> collectTilesetImageReferences(const XmlFile& map_file, std::vector<FileReference>& references)
{
   std::vector<LevelCheckFinding> unreadable_tilesets;
   const auto map_directory = map_file._path.parent_path();

   for (const auto* tileset : findDescendants(*map_file._document, "tileset"))
   {
      const auto source = attributeText(*tileset, "source");
      const auto tileset_path = map_directory / pathFromUtf8(source);
      std::error_code error;
      if (source.empty() || !std::filesystem::exists(tileset_path, error))
      {
         continue;
      }

      const auto tileset_file = loadXmlFile(tileset_path);
      if (!tileset_file.has_value())
      {
         unreadable_tilesets.push_back({tileset_file.error(), {{map_file._path, tileset->GetLineNum(), "tileset"}}});
         continue;
      }

      for (const auto* image : findDescendants(*tileset_file->_document, "image"))
      {
         const auto image_source = attributeText(*image, "source");
         if (!image_source.empty())
         {
            references.push_back(
               {"tsx image",
                image_source,
                tileset_path.parent_path() / pathFromUtf8(image_source),
                {tileset_path, image->GetLineNum(), source}}
            );
         }
      }
   }

   return unreadable_tilesets;
}

}  // namespace

LevelCheckResult checkFileReferences(const XmlFile& map_file, const std::filesystem::path& game_directory)
{
   std::vector<FileReference> references;
   collectPropertyReferences(map_file, game_directory, references);
   collectLayerSourceReferences(map_file, references);
   auto unreadable_tilesets = collectTilesetImageReferences(map_file, references);

   // one finding per missing file name, ordered by kind and name, listing every object using it
   std::set<std::pair<std::string, std::string>> distinct_references;
   std::map<std::pair<std::string, std::string>, LevelCheckFinding> missing_files;
   for (auto& reference : references)
   {
      auto key = std::make_pair(reference._kind, reference._value);
      distinct_references.insert(key);

      std::error_code error;
      if (std::filesystem::exists(reference._resolved_path, error))
      {
         continue;
      }

      auto& finding = missing_files[std::move(key)];
      if (finding._locations.empty())
      {
         finding._message =
            std::format("{} = \"{}\" -> {}", reference._kind, reference._value, displayPath(reference._resolved_path, game_directory));
      }
      finding._locations.push_back(std::move(reference._location));
   }

   LevelCheckResult result{
      ._check = LevelCheck::FileReferences,
      ._summary = std::format("{} file references, {} distinct", references.size(), distinct_references.size()),
      ._findings = std::move(unreadable_tilesets),
   };

   for (auto& [key, finding] : missing_files)
   {
      result._findings.push_back(std::move(finding));
   }

   return result;
}
