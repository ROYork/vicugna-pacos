#pragma once

#include "AlpacaTime.h"
#include <glaze/glaze.hpp>
#include <chrono>
#include <optional>
#include "vp/json_opts.h"

namespace vp {

/**
 * @brief Market Calendar Data
 *
 * https://paper-api.alpaca.markets/v2/calendar
 *
 * Example API Return Value
 * @code
 *  {
 *    "close": "16:00",
 *    "date": "2025-08-18",
 *    "open": "09:30",
 *    "session_close": "2000",
 *    "session_open": "0400",
 *    "settlement_date": "2025-08-19"
 *  }
 * @endcode
 */
struct Calendar
{
  /// The time the market closes at on this date in “%H:%M” format
  std::string close  = vp::strEpoch();

  /// Date string in “%Y-%m-%d” format
  std::string date  = vp::strEpoch();

  ///The time the market opens at on this date in “%H:%M” format
  std::string open  = vp::strEpoch();

  /// Date string in “%Y-%m-%d” format. Representing the settlement date for the trade date.
  std::string settlement_date = vp::strEpoch();

  /// Extended session open/close in HHMM format (e.g. "0400"/"2000"), when provided
  std::optional<std::string> session_open;
  std::optional<std::string> session_close;

  timepoint_t closes() const;
  timepoint_t opens() const;
  // timepoint_t nextOpen() {return vp::parse_timestamp(next_open);}
  // timepoint_t nextClose(){return vp::parse_timestamp(next_close);}

  std::string to_json() const;
  static Calendar from_json(const std::string &jsonStr);

  // Three-way comparison operator
  bool operator==(const Calendar& other) const = default;
};

} // namespace vp

// Outside of alpaca namespace
template <>
struct glz::meta<vp::Calendar>
{
  using T = vp::Calendar;
  static constexpr auto value = glz::object(
    "close", &T::close,
    "date", &T::date,
    "open", &T::open,
    "settlement_date", &T::settlement_date,
    "session_open", &T::session_open,
    "session_close", &T::session_close
  );
};

namespace vp {

/**
 * @brief UTC offset ("-04:00" during US daylight time, "-05:00" otherwise) of the
 * US exchanges' local time (America/New_York) on a calendar date "YYYY-MM-DD".
 *
 * DST runs from the second Sunday of March to the first Sunday of November. All
 * session times are after the 02:00 changeover, so the date alone is enough.
 */
inline std::string new_york_offset(std::string_view ymd)
{
  using namespace std::chrono;
  if (ymd.size() < 10)
  {
    throw std::runtime_error("new_york_offset: invalid date: " + std::string(ymd));
  }
  const int y = std::stoi(std::string(ymd.substr(0, 4)));
  const unsigned m = static_cast<unsigned>(std::stoi(std::string(ymd.substr(5, 2))));
  const unsigned d = static_cast<unsigned>(std::stoi(std::string(ymd.substr(8, 2))));
  const sys_days day{year{y} / month{m} / std::chrono::day{d}};
  const sys_days dst_start{year_month_day{year{y} / March / Sunday[2]}};
  const sys_days dst_end{year_month_day{year{y} / November / Sunday[1]}};
  return (day >= dst_start && day < dst_end) ? "-04:00" : "-05:00";
}

} // namespace vp

/**
 * @brief Convert \c close property to a \c timepoint_t
 */
inline vp::timepoint_t vp::Calendar::closes() const
{
  // open/close are local exchange (Eastern) times
  std::string closeTime =
    std::format("{}T{}:00{}", this->date, this->close, vp::new_york_offset(this->date));

  return vp::parse_timestamp(closeTime);
}

/**
 * @brief Convert \c open property to a \c timepoint_t
 */
inline vp::timepoint_t vp::Calendar::opens() const
{
  std::string openTime =
    std::format("{}T{}:00{}", this->date, this->open, vp::new_york_offset(this->date));

  return vp::parse_timestamp(openTime);
}



inline std::string vp::Calendar::to_json() const
{
  std::string json_string{};
  auto error = glz::write_json(*this, json_string);
  if (error)
  {
    std::cerr << "error:" << __FUNCTION__
              << "json conversion failed with error: " << error;
    return std::string("");
  }
  else
  {
    return json_string;
  }
}

inline vp::Calendar vp::Calendar::from_json(const std::string &jsonStr)
{
  vp::Calendar obj;
  auto ec = glz::read<vp::json_read_opts>(obj, jsonStr);
  if (ec)
  {
    throw std::runtime_error("Failed to parse Calendar JSON: " +
                             std::to_string(static_cast<int>(ec)));
  }
  return obj;
}
