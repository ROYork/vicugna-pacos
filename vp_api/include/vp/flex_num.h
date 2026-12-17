#pragma once
/**
 * vp::flex<&T::member> — lenient numeric JSON member for glz::meta.
 *
 * Alpaca sends most numbers as JSON strings ("123.45") but some endpoints send bare
 * numbers, and fields that are normally present can be null. This wrapper reads
 * either form into a plain arithmetic member (so the structs stay usable in math):
 *
 *   "12.5" -> 12.5     12.5 -> 12.5     null -> member left unchanged
 *                                       (std::optional members are reset)
 *   "" on a std::optional member -> reset
 *
 * Values are written as bare JSON numbers.
 */
#include <glaze/glaze.hpp>
#include <charconv>
#include <string>
#include <type_traits>

namespace vp {

template <class T>
struct flex_t
{
  static constexpr bool glaze_wrapper = true;
  using value_type = T;
  T& val;
};

template <auto MemPtr>
inline constexpr auto flex = [](auto&& v) {
  using V = std::remove_reference_t<decltype(v.*MemPtr)>;
  return flex_t<V>{v.*MemPtr};
};

} // namespace vp

template <class T>
struct glz::from<glz::JSON, vp::flex_t<T>>
{
  template <auto Opts>
  static void op(auto&& w, auto&& ctx, auto&& it, auto&& end)
  {
    glz::skip_ws<Opts>(ctx, it, end);
    if (bool(ctx.error)) return;
    if (it == end) { ctx.error = glz::error_code::unexpected_end; return; }

    if (*it == 'n')  // null
    {
      if (end - it >= 4 && std::string_view(&*it, 4) == "null")
      {
        it += 4;
        if constexpr (glz::nullable_t<T>) w.val.reset();
      }
      else
      {
        ctx.error = glz::error_code::syntax_error;
      }
      return;
    }

    if (*it == '"')
    {
      std::string s;
      glz::parse<glz::JSON>::op<Opts>(s, ctx, it, end);
      if (bool(ctx.error)) return;
      if constexpr (glz::nullable_t<T>)
      {
        using U = typename T::value_type;
        if (s.empty()) { w.val.reset(); return; }
        U u{};
        auto r = std::from_chars(s.data(), s.data() + s.size(), u);
        if (r.ec != std::errc{} || r.ptr != s.data() + s.size())
          ctx.error = glz::error_code::parse_number_failure;
        else
          w.val = u;
      }
      else
      {
        auto r = std::from_chars(s.data(), s.data() + s.size(), w.val);
        if (r.ec != std::errc{} || r.ptr != s.data() + s.size())
          ctx.error = glz::error_code::parse_number_failure;
      }
    }
    else
    {
      glz::parse<glz::JSON>::op<Opts>(w.val, ctx, it, end);
    }
  }
};

template <class T>
struct glz::to<glz::JSON, vp::flex_t<T>>
{
  template <auto Opts>
  static void op(auto&& w, auto&& ctx, auto&& b, auto&& ix) noexcept
  {
    glz::serialize<glz::JSON>::op<Opts>(w.val, ctx, b, ix);
  }
};
