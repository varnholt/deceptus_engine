#pragma once

#include <optional>
#include <string>

namespace Easing
{

/// \brief how a value moves from its start to its end over time.
enum class Curve
{
   Linear,     //!< constant speed
   EaseIn,     //!< starts slow, ends fast
   EaseOut,    //!< starts fast, ends slow
   EaseInOut,  //!< slow at both ends
};

/// \brief maps linear progress onto a curve.
/// \param curve the curve to follow.
/// \param progress linear progress, clamped to 0..1.
/// \return eased progress, 0 at the start and 1 at the end.
float apply(Curve curve, float progress);

/// \brief reads a curve from its name in a config file.
/// \param name one of linear, ease_in, ease_out, ease_in_out.
/// \return the curve, or nothing for an unknown name.
std::optional<Curve> fromName(const std::string& name);

}  // namespace Easing
