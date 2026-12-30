#pragma once

#include <filesystem>
#include <string>
#include <vector>

/// \brief the checks a level is run through; each catches one way a level sync breaks the engine side
enum class LevelCheck
{
   DuplicateObjectNames,  //!< the engine finds objects by name, so a name used twice picks one of them
   ScriptReferences,      //!< level.lua names objects that the map has to contain
   FileReferences,        //!< files the map points to have to exist
   PropertyNames,         //!< a property nobody reads, such as a mistyped one, is ignored without a word
};

/// \brief where a finding was made, so an artist can find it in tiled or in the script
struct FindingLocation
{
   std::filesystem::path _file;
   int _line = 0;             //!< 1-based, 0 when the line is not known
   std::string _description;  //!< what sits there, e.g. `id 959 layer "enemies" @ (5185, 3408)`
};

/// \brief one problem a check found, with every place it shows up
struct LevelCheckFinding
{
   std::string _message;
   std::vector<FindingLocation> _locations;
};

/// \brief the outcome of one check on one level
struct LevelCheckResult
{
   [[nodiscard]] bool hasPassed() const
   {
      return _findings.empty();
   }

   LevelCheck _check = LevelCheck::DuplicateObjectNames;
   std::string _summary;  //!< what was looked at, e.g. "61 name lookups", so a pass is not mistaken for a skipped check
   std::vector<LevelCheckFinding> _findings;
};
