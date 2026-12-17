#pragma once
#include <glaze/glaze.hpp>


namespace vp {

/**
 * @brief Which calendar date the calendar endpoint filters on.
 */
enum class CalendarDateType
{
  TRADING, ///< "TRADING"
  SETTLEMENT ///< "SETTLEMENT"
};

} // namespace vp


// *****************************************************************************
// Enum Function declarations - Outside the alpca namespace
// *****************************************************************************
std::string to_json(vp::CalendarDateType obj);
std::string to_str(vp::CalendarDateType obj);
vp::CalendarDateType CalendarDateType_from_str(std::string_view str);
vp::CalendarDateType CalendarDateType_from_json(std::string_view str);
bool is_CalendarDateType(std::string_view str);



// *****************************************************************************
// glz::meta information - Outside the alpca namespace
// *****************************************************************************

/// glz::meta information for CalendarDateType
template <>
struct glz::meta<vp::CalendarDateType>
{
  using enum vp::CalendarDateType;
  static constexpr auto value = glz::enumerate(
    "TRADING", TRADING,
    "SETTLEMENT", SETTLEMENT
    );
};


// *****************************************************************************
// Enum Utility Function Implementations - Outside the alpca namespace
// *****************************************************************************


/**
 * @brief Returns a json text representation of the enum value wrapped in " characters:
 *  returns "TRADING" or "SETTLEMENT" for this enum.
 *  @code
 *  std::cout << to_json(vp::CalendarDateType::TRADING);
 *  // "TRADING"
 *  @endcode
 */
inline std::string to_json(vp::CalendarDateType obj)
{
  return glz::write_json(obj).value_or("CalendarDateType::to_json::error");
}

/**
 * @brief Returns the raw text representation of the enum:
 *  returns TRADING or SETTLEMENT for this enum.
 *  @code
 *  std::cout << to_json(vp::CalendarDateType::TRADING);
 *  // TRADING
 *  @endcode
 */
inline std::string to_str(vp::CalendarDateType obj)
{
  std::string out =to_json(obj);
  return out.substr(1, out.size() - 2);
}

/**
 * @brief Convert a string_view to a vp::CalendarDateType object.
 */
inline vp::CalendarDateType CalendarDateType_from_str(std::string_view str)
{
  vp::CalendarDateType s;
  const std::string json = "\"" + std::string(str) + "\"";
  auto error = glz::read_json(s, json);
  if (error)
  {
    // Check to see if the user passed a json type wrapped in quotes.
    auto error2 = glz::read_json(s, str);
    if(!error2)
    {
      return s;
    }
    throw std::invalid_argument("Invalid CalendarDateType string: " + std::string(str));
  }
  return s;
}

/**
 * @brief Convert a string_view to a vp::CalendarDateType object.
 */
inline vp::CalendarDateType CalendarDateType_from_json(std::string_view str)
{
  vp::CalendarDateType s;
  auto error = glz::read_json(s, str);
  if (error)
  {
    const std::string json = "\"" + std::string(str) + "\"";
    auto error2 = glz::read_json(s, json);
    if(!error2)
    {
      return s;
    }
    throw std::invalid_argument("Invalid CalendarDateType string: " + std::string(str));
  }
  return s;
}

/**
 * @brief Returns true if the string_view is a valid 'CalendarDateType'.
 */
inline bool is_CalendarDateType(std::string_view str)
{
  vp::CalendarDateType s;

  auto error = glz::read_json(s, str);
  if(!error)
  {
    return true;
  }
  else
  {
    std::string json = "\"" + std::string(str) + "\"";
    auto error2 = glz::read_json(s, json);
    if(!error2)
    {
      return true;
    }
  }
  return false;
}
