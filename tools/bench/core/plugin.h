#pragma once

#include <string_view>

class CommandLine;

//! exit codes every plugin shares; a plugin numbers its own failures from 2 up
constexpr auto exit_code_success = 0;
constexpr auto exit_code_bad_arguments = 1;

/// \brief one tool inside the workbench
///
/// a plugin gets a page in the workbench window and, optionally, a command line mode reached
/// through `workbench <command name> [arguments]` so batch files can run it without a window.
/// plugins are compiled into the workbench and listed in plugins/plugins.cpp.
class WorkbenchPlugin
{
public:
   virtual ~WorkbenchPlugin() = default;

   //! the name used on the command line, e.g. `generate_ao`
   [[nodiscard]] virtual std::string_view commandName() const = 0;

   //! the name in the workbench's navigation and the heading above the plugin
   [[nodiscard]] virtual std::string_view title() const = 0;

   //! the navigation group the plugin is listed under; plugins of one category are adjacent
   [[nodiscard]] virtual std::string_view category() const = 0;

   //! one sentence shown under the heading, saying what the plugin is for
   [[nodiscard]] virtual std::string_view description() const = 0;

   //! the navigation icon, a code point of the windows icon font (segoe fluent icons)
   [[nodiscard]] virtual char16_t icon() const = 0;

   /// \brief whether the page is listed in the navigation; a page opened another way, such as the
   ///        settings behind the gear, is not
   [[nodiscard]] virtual bool isListedInNavigation() const;

   /// \brief draws the plugin's interface into its page, filling the available region
   virtual void drawUi() = 0;

   /// \brief runs the plugin without a window
   /// \return the process exit code
   [[nodiscard]] virtual int runCommandLine(const CommandLine& command_line);

   virtual void printUsage() const;
};
