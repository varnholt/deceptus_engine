#pragma once

#include <expected>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "tinyxml2.h"

/// \brief a parsed xml file, a tmx map or a tsx tileset, with the path it was read from
struct XmlFile
{
   std::filesystem::path _path;
   std::unique_ptr<tinyxml2::XMLDocument> _document;  //!< held by pointer since tinyxml2 documents cannot move
};

/// \return the parsed file, or a message saying why it could not be read
[[nodiscard]] std::expected<XmlFile, std::string> loadXmlFile(const std::filesystem::path& path);

/// \brief every element of that name below the node, at any depth, in document order
///
/// tiled nests object groups inside group layers, so the checks never look at direct children only
[[nodiscard]] std::vector<const tinyxml2::XMLElement*> findDescendants(const tinyxml2::XMLNode& node, std::string_view element_name);

/// \return the attribute's value, or the fallback when the element does not have it
[[nodiscard]] std::string attributeText(const tinyxml2::XMLElement& element, const char* attribute_name, std::string_view fallback = {});

/// \brief a path from utf-8 text, as tiled writes file names into its maps
[[nodiscard]] std::filesystem::path pathFromUtf8(std::string_view text);

/// \brief a path as utf-8 text with forward slashes, for reports
[[nodiscard]] std::string utf8FromPath(const std::filesystem::path& path);

/// \brief a path for reports: relative to the base directory when inside it, otherwise as it is
[[nodiscard]] std::string displayPath(const std::filesystem::path& path, const std::filesystem::path& base_directory);
