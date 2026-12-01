#include "workbenchplugin.h"

#include <iostream>

namespace
{
constexpr auto exit_code_no_command_line = 1;
}

int WorkbenchPlugin::runCommandLine(const CommandLine& /*command_line*/)
{
   printUsage();
   return exit_code_no_command_line;
}

void WorkbenchPlugin::printUsage() const
{
   std::cout << commandName() << " has no command line mode; run the workbench without arguments to use it\n";
}
