#pragma once
#include <cctype>
#include <format>
#include <optional>
#include <type_traits>
#include <string>
#include <string_view>

namespace vp {

/// Percent-encode a URL query or path component (RFC 3986 unreserved characters are kept).
inline std::string url_encode(std::string_view in)
{
  static constexpr char hex[] = "0123456789ABCDEF";
  std::string out;
  out.reserve(in.size());
  for (unsigned char c : in)
  {
    if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
    {
      out += static_cast<char>(c);
    }
    else
    {
      out += '%';
      out += hex[c >> 4];
      out += hex[c & 0xF];
    }
  }
  return out;
}

/// Builds "a=1&b=x%2Cy" query strings; values are percent-encoded.
class QueryBuilder
{
public:
  QueryBuilder& add(std::string_view name, std::string_view value)
  {
    if (!m_q.empty()) m_q += '&';
    m_q += name;
    m_q += '=';
    m_q += url_encode(value);
    return *this;
  }
  template <class T>
  QueryBuilder& add(std::string_view name, const std::optional<T>& value)
  {
    if (value) add_value(name, *value);
    return *this;
  }
  QueryBuilder& add_bool(std::string_view name, const std::optional<bool>& value)
  {
    if (value) add(name, *value ? "true" : "false");
    return *this;
  }
  /// "?a=1&b=2", or "" when empty
  std::string query() const { return m_q.empty() ? std::string() : "?" + m_q; }
  const std::string& str() const { return m_q; }

private:
  template <class T>
  void add_value(std::string_view name, const T& v)
  {
    if constexpr (std::is_convertible_v<T, std::string_view>) add(name, std::string_view(v));
    else if constexpr (std::is_arithmetic_v<T>) add(name, std::format("{}", v));
    else static_assert(sizeof(T) == 0, "QueryBuilder: convert enums with to_str() first");
  }
  std::string m_q;
};

} // namespace vp
