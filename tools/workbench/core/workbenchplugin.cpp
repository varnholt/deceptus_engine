#include "workbenchplugin.h"

#include <iostream>

int WorkbenchPlugin::runCommandLine(const CommandLine& /*command_line*/)
{
   printUsage();
   return exit_code_bad_arguments;
}

void WorkbenchPlugin::printUsage() const
{
   std::cout << commandName() << " has no command line mode; run the workbench without arguments to use it\n";
}
