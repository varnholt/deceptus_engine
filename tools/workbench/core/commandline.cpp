#include "commandline.h"

#include <algorithm>

namespace
{
bool isOption(const std::string& argument)
{
   return (argument.size() > 1) && (argument.front() == '-');
}

std::string stripDashes(const std::string& argument)
{
   return argument.substr(argument.find_first_not_of('-'));
}
}  // namespace

CommandLine::CommandLine(int argument_count, char* arguments[], int first_argument_index)
{
   for (auto argument_index = first_argument_index; argument_index < argument_count; argument_index++)
   {
      const std::string argument = arguments[argument_index];

      if (!isOption(argument))
      {
         _positional_arguments.push_back(argument);
         continue;
      }

      const auto name_and_value = stripDashes(argument);
      const auto equals_position = name_and_value.find('=');

      if (equals_position != std::string::npos)
      {
         _options.push_back({name_and_value.substr(0, equals_position), name_and_value.substr(equals_position + 1)});
         continue;
      }

      // a separate value belongs to the option unless it is an option itself
      const auto has_separate_value = (argument_index + 1 < argument_count) && !isOption(arguments[argument_index + 1]);
      if (has_separate_value)
      {
         _options.push_back({name_and_value, std::string{arguments[argument_index + 1]}});
         argument_index++;
         continue;
      }

      _options.push_back({name_and_value, std::nullopt});
   }
}

bool CommandLine::hasOption(std::string_view long_name, std::string_view short_name) const
{
   return std::ranges::any_of(_options, [&](const auto& option) { return (option._name == long_name) || (option._name == short_name); });
}

std::optional<std::string> CommandLine::optionValue(std::string_view long_name, std::string_view short_name) const
{
   const auto option = std::ranges::find_if(
      _options, [&](const auto& candidate) { return (candidate._name == long_name) || (candidate._name == short_name); }
   );

   if (option == _options.end())
   {
      return std::nullopt;
   }

   return option->_value;
}

const std::vector<std::string>& CommandLine::positionalArguments() const
{
   return _positional_arguments;
}

bool CommandLine::isEmpty() const
{
   return _options.empty() && _positional_arguments.empty();
}
