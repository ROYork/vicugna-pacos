#pragma once
#include <glaze/glaze.hpp>

namespace vp {

/// Options used when parsing responses from Alpaca. Unknown keys are ignored
/// so new fields added by the server do not break existing clients.
inline constexpr glz::opts json_read_opts{.error_on_unknown_keys = false};

} // namespace vp
