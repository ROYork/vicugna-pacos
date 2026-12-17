#pragma once
#include <glaze/glaze.hpp>


namespace vp {

/**
 * @brief Borrow status of a US equity asset (omitted for other classes).
 */
enum class AssetBorrowStatus
{
  easy_to_borrow, ///< "easy_to_borrow"
  hard_to_borrow ///< "hard_to_borrow"
};

} // namespace vp


// *****************************************************************************
// Enum Function declarations - Outside the alpca namespace
// *****************************************************************************
std::string to_json(vp::AssetBorrowStatus obj);
std::string to_str(vp::AssetBorrowStatus obj);
vp::AssetBorrowStatus AssetBorrowStatus_from_str(std::string_view str);
vp::AssetBorrowStatus AssetBorrowStatus_from_json(std::string_view str);
bool is_AssetBorrowStatus(std::string_view str);



// *****************************************************************************
// glz::meta information - Outside the alpca namespace
// *****************************************************************************

/// glz::meta information for AssetBorrowStatus
template <>
struct glz::meta<vp::AssetBorrowStatus>
{
  using enum vp::AssetBorrowStatus;
  static constexpr auto value = glz::enumerate(
    "easy_to_borrow", easy_to_borrow,
    "hard_to_borrow", hard_to_borrow
    );
};


// *****************************************************************************
// Enum Utility Function Implementations - Outside the alpca namespace
// *****************************************************************************


/**
 * @brief Returns a json text representation of the enum value wrapped in " characters:
 *  returns "easy_to_borrow" or "hard_to_borrow" for this enum.
 *  @code
 *  std::cout << to_json(vp::AssetBorrowStatus::easy_to_borrow);
 *  // "easy_to_borrow"
 *  @endcode
 */
inline std::string to_json(vp::AssetBorrowStatus obj)
{
  return glz::write_json(obj).value_or("AssetBorrowStatus::to_json::error");
}

/**
 * @brief Returns the raw text representation of the enum:
 *  returns easy_to_borrow or hard_to_borrow for this enum.
 *  @code
 *  std::cout << to_json(vp::AssetBorrowStatus::easy_to_borrow);
 *  // easy_to_borrow
 *  @endcode
 */
inline std::string to_str(vp::AssetBorrowStatus obj)
{
  std::string out =to_json(obj);
  return out.substr(1, out.size() - 2);
}

/**
 * @brief Convert a string_view to a vp::AssetBorrowStatus object.
 */
inline vp::AssetBorrowStatus AssetBorrowStatus_from_str(std::string_view str)
{
  vp::AssetBorrowStatus s;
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
    throw std::invalid_argument("Invalid AssetBorrowStatus string: " + std::string(str));
  }
  return s;
}

/**
 * @brief Convert a string_view to a vp::AssetBorrowStatus object.
 */
inline vp::AssetBorrowStatus AssetBorrowStatus_from_json(std::string_view str)
{
  vp::AssetBorrowStatus s;
  auto error = glz::read_json(s, str);
  if (error)
  {
    const std::string json = "\"" + std::string(str) + "\"";
    auto error2 = glz::read_json(s, json);
    if(!error2)
    {
      return s;
    }
    throw std::invalid_argument("Invalid AssetBorrowStatus string: " + std::string(str));
  }
  return s;
}

/**
 * @brief Returns true if the string_view is a valid 'AssetBorrowStatus'.
 */
inline bool is_AssetBorrowStatus(std::string_view str)
{
  vp::AssetBorrowStatus s;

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
