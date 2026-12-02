#include "flowfield.h"

#include <cmath>
#include <cstdint>
#include <memory>

#include <lua.hpp>

namespace
{
// keeps the centre, where most fields vanish, from dividing by zero
constexpr auto magnitude_epsilon = 1e-8;
constexpr auto channel_maximum = 255.0;
constexpr auto flow_function_name = "flow";
constexpr auto script_chunk_name = "=flow field";

using LuaStatePointer = std::unique_ptr<lua_State, decltype(&lua_close)>;

std::uint8_t encodeComponent(double component)
{
   return static_cast<std::uint8_t>((component + 1.0) / 2.0 * channel_maximum);
}

/// positions are evaluated in double precision, as numpy did, so the truncation to 8 bits lands
/// on the same values as in the textures that were generated with the python script
double gridCoordinate(unsigned int index, unsigned int size)
{
   if (size < 2)
   {
      return -1.0;
   }

   return -1.0 + (2.0 * static_cast<double>(index) / static_cast<double>(size - 1));
}

/// only what a field needs: no io, os or package library, so a script cannot touch files
LuaStatePointer createSandbox()
{
   LuaStatePointer state{luaL_newstate(), &lua_close};
   luaL_requiref(state.get(), LUA_GNAME, luaopen_base, 1);
   luaL_requiref(state.get(), LUA_MATHLIBNAME, luaopen_math, 1);
   lua_pop(state.get(), 2);
   return state;
}

std::string popError(lua_State* state)
{
   std::string message = lua_tostring(state, -1);
   lua_pop(state, 1);
   return message;
}
}  // namespace

const std::array<FlowFieldPreset, 3> flow_field_presets{{
   {"gradient", "-- everything flows towards the centre\nfunction flow(x, y)\n   return -x, -y\nend\n"},
   {"swirl", "-- a clockwise rotation around the centre\nfunction flow(x, y)\n   return y, -x\nend\n"},
   {"spiral", "-- the swirl pulled towards the centre: an inward spiral\nfunction flow(x, y)\n   return -x + y, -y - x\nend\n"},
}};

std::expected<sf::Image, std::string> generateFlowField(std::string_view script, unsigned int size)
{
   const auto sandbox = createSandbox();
   auto* state = sandbox.get();

   if ((luaL_loadbuffer(state, script.data(), script.size(), script_chunk_name) != LUA_OK) || (lua_pcall(state, 0, 0, 0) != LUA_OK))
   {
      return std::unexpected(popError(state));
   }

   lua_getglobal(state, flow_function_name);
   if (!lua_isfunction(state, -1))
   {
      return std::unexpected("the script does not define flow(x, y)");
   }
   lua_pop(state, 1);

   sf::Image field({size, size}, sf::Color::Black);

   for (auto row = 0u; row < size; row++)
   {
      for (auto column = 0u; column < size; column++)
      {
         lua_getglobal(state, flow_function_name);
         lua_pushnumber(state, gridCoordinate(column, size));
         lua_pushnumber(state, gridCoordinate(row, size));

         if (lua_pcall(state, 2, 2, 0) != LUA_OK)
         {
            return std::unexpected(popError(state));
         }

         if (!lua_isnumber(state, -2) || !lua_isnumber(state, -1))
         {
            return std::unexpected("flow(x, y) has to return two numbers");
         }

         const auto direction_x = lua_tonumber(state, -2);
         const auto direction_y = lua_tonumber(state, -1);
         lua_pop(state, 2);

         const auto magnitude = std::sqrt((direction_x * direction_x) + (direction_y * direction_y)) + magnitude_epsilon;
         field.setPixel({column, row}, sf::Color(encodeComponent(direction_x / magnitude), encodeComponent(direction_y / magnitude), 0));
      }
   }

   return field;
}
