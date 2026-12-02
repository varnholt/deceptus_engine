#include "xmlfile.h"

#include <format>
#include <fstream>
#include <iterator>

namespace
{
void collectDescendants(const tinyxml2::XMLNode& node, std::string_view element_name, std::vector<const tinyxml2::XMLElement*>& elements)
{
   for (const auto* child = node.FirstChildElement(); child != nullptr; child = child->NextSiblingElement())
   {
      if (element_name == child->Name())
      {
         elements.push_back(child);
      }

      collectDescendants(*child, element_name, elements);
   }
}
}  // namespace

std::expected<XmlFile, std::string> loadXmlFile(const std::filesystem::path& path)
{
   // read through the stream rather than tinyxml2's LoadFile, which takes a narrow file name
   std::ifstream file(path, std::ios::binary);
   if (!file)
   {
      return std::unexpected(utf8FromPath(path) + " cannot be opened");
   }

   const std::string contents{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};

   XmlFile xml_file{path, std::make_unique<tinyxml2::XMLDocument>()};
   if (xml_file._document->Parse(contents.data(), contents.size()) != tinyxml2::XML_SUCCESS)
   {
      const auto& document = *xml_file._document;
      return std::unexpected(
         std::format("{} is not valid xml: {} in line {}", utf8FromPath(path), document.ErrorName(), document.GetErrorLineNum())
      );
   }

   return xml_file;
}

std::vector<const tinyxml2::XMLElement*> findDescendants(const tinyxml2::XMLNode& node, std::string_view element_name)
{
   std::vector<const tinyxml2::XMLElement*> elements;
   collectDescendants(node, element_name, elements);
   return elements;
}

std::string attributeText(const tinyxml2::XMLElement& element, const char* attribute_name, std::string_view fallback)
{
   const auto* value = element.Attribute(attribute_name);
   return (value != nullptr) ? std::string{value} : std::string{fallback};
}

std::filesystem::path pathFromUtf8(std::string_view text)
{
   return std::filesystem::path{std::u8string{text.begin(), text.end()}};
}

std::string utf8FromPath(const std::filesystem::path& path)
{
   const auto text = path.generic_u8string();
   return std::string{text.begin(), text.end()};
}

std::string displayPath(const std::filesystem::path& path, const std::filesystem::path& base_directory)
{
   const auto normal_path = path.lexically_normal();
   const auto relative_path = normal_path.lexically_relative(base_directory.lexically_normal());
   const auto is_inside = !relative_path.empty() && (*relative_path.begin() != "..");
   return utf8FromPath(is_inside ? relative_path : normal_path);
}
