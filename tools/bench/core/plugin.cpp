#include "plugin.h"

#include <iostream>

#include "toolname.h"

bool Plugin::isListedInNavigation() const
{
   return true;
}

int Plugin::runCommandLine(const CommandLine& /*command_line*/)
{
   printUsage();
   return exit_code_bad_arguments;
}

void Plugin::printUsage() const
{
   std::cout << commandName() << " has no command line mode; run " << tool_name << " without arguments to use it\n";
}
