#pragma once
#include <glaze/glaze.hpp>
#include <string>

namespace vp {

/// Chronological order of market data responses.
enum class Sort
{
  asc,  ///< "asc"
  desc  ///< "desc"
};

} // namespace vp

/// Raw text of the enum ("asc" / "desc"), as used in query strings.
/// (Global namespace like the other enum helpers, so unqualified calls find all of them.)
inline std::string to_str(vp::Sort s) { return s == vp::Sort::asc ? "asc" : "desc"; }

template <>
struct glz::meta<vp::Sort>
{
  using enum vp::Sort;
  static constexpr auto value = glz::enumerate(asc, desc);
};
