#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// \brief minimal command line reader for the asset tools
///
/// accepts `--name=value`, `--name value`, `-n value` and positional arguments. an option is
/// looked up by its long and short name, so callers never see which spelling was used.
class CommandLine
{
public:
   /// \param first_argument_index arguments before this index are skipped: the program name,
   ///                             and for a plugin also the plugin's command name
   CommandLine(int argument_count, char* arguments[], int first_argument_index);

   [[nodiscard]] bool hasOption(std::string_view long_name, std::string_view short_name) const;
   [[nodiscard]] std::optional<std::string> optionValue(std::string_view long_name, std::string_view short_name) const;
   [[nodiscard]] const std::vector<std::string>& positionalArguments() const;
   [[nodiscard]] bool isEmpty() const;

private:
   struct Option
   {
      std::string _name;
      std::optional<std::string> _value;
   };

   std::vector<Option> _options;
   std::vector<std::string> _positional_arguments;
};
