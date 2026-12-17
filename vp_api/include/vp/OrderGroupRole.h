#pragma once
#include <glaze/glaze.hpp>


namespace vp {

/**
 * @brief Role of an order within a bracket, oto or oco group.
 */
enum class OrderGroupRole
{
  entry, ///< "entry"
  take_profit, ///< "take_profit"
  stop_loss ///< "stop_loss"
};

} // namespace vp


// *****************************************************************************
// Enum Function declarations - Outside the alpca namespace
// *****************************************************************************
std::string to_json(vp::OrderGroupRole obj);
std::string to_str(vp::OrderGroupRole obj);
vp::OrderGroupRole OrderGroupRole_from_str(std::string_view str);
vp::OrderGroupRole OrderGroupRole_from_json(std::string_view str);
bool is_OrderGroupRole(std::string_view str);



// *****************************************************************************
// glz::meta information - Outside the alpca namespace
// *****************************************************************************

/// glz::meta information for OrderGroupRole
template <>
struct glz::meta<vp::OrderGroupRole>
{
  using enum vp::OrderGroupRole;
  static constexpr auto value = glz::enumerate(
    "entry", entry,
    "take_profit", take_profit,
    "stop_loss", stop_loss
    );
};


// *****************************************************************************
// Enum Utility Function Implementations - Outside the alpca namespace
// *****************************************************************************


/**
 * @brief Returns a json text representation of the enum value wrapped in " characters:
 *  returns "entry" or "take_profit" for this enum.
 *  @code
 *  std::cout << to_json(vp::OrderGroupRole::entry);
 *  // "entry"
 *  @endcode
 */
inline std::string to_json(vp::OrderGroupRole obj)
{
  return glz::write_json(obj).value_or("OrderGroupRole::to_json::error");
}

/**
 * @brief Returns the raw text representation of the enum:
 *  returns entry or take_profit for this enum.
 *  @code
 *  std::cout << to_json(vp::OrderGroupRole::entry);
 *  // entry
 *  @endcode
 */
inline std::string to_str(vp::OrderGroupRole obj)
{
  std::string out =to_json(obj);
  return out.substr(1, out.size() - 2);
}

/**
 * @brief Convert a string_view to a vp::OrderGroupRole object.
 */
inline vp::OrderGroupRole OrderGroupRole_from_str(std::string_view str)
{
  vp::OrderGroupRole s;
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
    throw std::invalid_argument("Invalid OrderGroupRole string: " + std::string(str));
  }
  return s;
}

/**
 * @brief Convert a string_view to a vp::OrderGroupRole object.
 */
inline vp::OrderGroupRole OrderGroupRole_from_json(std::string_view str)
{
  vp::OrderGroupRole s;
  auto error = glz::read_json(s, str);
  if (error)
  {
    const std::string json = "\"" + std::string(str) + "\"";
    auto error2 = glz::read_json(s, json);
    if(!error2)
    {
      return s;
    }
    throw std::invalid_argument("Invalid OrderGroupRole string: " + std::string(str));
  }
  return s;
}

/**
 * @brief Returns true if the string_view is a valid 'OrderGroupRole'.
 */
inline bool is_OrderGroupRole(std::string_view str)
{
  vp::OrderGroupRole s;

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
