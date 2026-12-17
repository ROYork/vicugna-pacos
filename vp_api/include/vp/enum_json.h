#pragma once
/**
 * Table driven JSON codec for enums whose wire values glz::enumerate cannot
 * express (for example an empty string "" as a legitimate value).
 *
 * Usage (at global scope, after the enum definition):
 *   VP_ENUM_JSON_TABLE(vp::OrderClass,
 *     {"simple", vp::OrderClass::simple},
 *     {"",       vp::OrderClass::empty})
 */
#include <glaze/glaze.hpp>
#include <array>
#include <string_view>
#include <utility>

#define VP_ENUM_JSON_TABLE(ENUM, ...)                                                        \
  template <>                                                                                \
  struct glz::from<glz::JSON, ENUM>                                                          \
  {                                                                                          \
    template <auto Opts>                                                                     \
    static void op(ENUM& value, auto&& ctx, auto&& it, auto&& end)                           \
    {                                                                                        \
      static constexpr std::pair<std::string_view, ENUM> table[] = {__VA_ARGS__};            \
      std::string s;                                                                         \
      glz::parse<glz::JSON>::op<Opts>(s, ctx, it, end);                                      \
      if (bool(ctx.error)) return;                                                           \
      for (const auto& [name, e] : table)                                                    \
      {                                                                                      \
        if (name == s) { value = e; return; }                                                \
      }                                                                                      \
      ctx.error = glz::error_code::unexpected_enum;                                          \
    }                                                                                        \
  };                                                                                         \
  template <>                                                                                \
  struct glz::to<glz::JSON, ENUM>                                                            \
  {                                                                                          \
    template <auto Opts>                                                                     \
    static void op(const ENUM& value, auto&& ctx, auto&& b, auto&& ix) noexcept              \
    {                                                                                        \
      static constexpr std::pair<std::string_view, ENUM> table[] = {__VA_ARGS__};            \
      for (const auto& [name, e] : table)                                                    \
      {                                                                                      \
        if (e == value)                                                                      \
        {                                                                                    \
          glz::serialize<glz::JSON>::op<Opts>(name, ctx, b, ix);                             \
          return;                                                                            \
        }                                                                                    \
      }                                                                                      \
      ctx.error = glz::error_code::syntax_error;                                             \
    }                                                                                        \
  };
