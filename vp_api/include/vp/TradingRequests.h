#pragma once
/// Query/body models for the non-order TradingClient endpoints.
#include <glaze/glaze.hpp>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "vp/AssetClass.h"
#include "vp/AssetExchange.h"
#include "vp/AssetStatus.h"
#include "vp/CalendarDateType.h"
#include "vp/url.h"

namespace vp {

/// Query of DELETE /v2/positions/{symbol}: close part or all of a position.
struct ClosePositionRequest
{
  std::optional<double> qty;          ///< Shares to close (qty XOR percentage)
  std::optional<double> percentage;   ///< 0 < percentage <= 100

  std::string query() const
  {
    if (qty && percentage) throw std::invalid_argument("ClosePositionRequest: set qty or percentage, not both");
    if (qty && !(*qty > 0)) throw std::invalid_argument("ClosePositionRequest: qty must be positive");
    if (percentage && !(*percentage > 0 && *percentage <= 100))
      throw std::invalid_argument("ClosePositionRequest: percentage must be in (0, 100]");
    QueryBuilder q;
    q.add("qty", qty);
    q.add("percentage", percentage);
    return q.query();
  }
};

/// Query of GET /v2/assets
struct GetAssetsRequest
{
  std::optional<AssetStatus> status;
  std::optional<AssetClass> asset_class;
  std::optional<AssetExchange> exchange;
  std::optional<std::string> attributes;   ///< comma separated, e.g. "ptp_no_exception,options_enabled"

  std::string query() const
  {
    QueryBuilder q;
    if (status) q.add("status", to_str(*status));
    if (asset_class) q.add("asset_class", to_str(*asset_class));
    if (exchange) q.add("exchange", to_str(*exchange));
    q.add("attributes", attributes);
    return q.query();
  }
};

/// Query of GET /v2/calendar
struct GetCalendarRequest
{
  std::optional<std::string> start;        ///< YYYY-MM-DD
  std::optional<std::string> end;          ///< YYYY-MM-DD
  std::optional<CalendarDateType> date_type;

  std::string query() const
  {
    QueryBuilder q;
    q.add("start", start);
    q.add("end", end);
    if (date_type) q.add("date_type", to_str(*date_type));
    return q.query();
  }
};

/// Query of GET /v2/account/portfolio/history
struct GetPortfolioHistoryRequest
{
  std::optional<std::string> period;             ///< e.g. "1M", "1A", "all"
  std::optional<std::string> timeframe;          ///< "1Min", "5Min", "15Min", "1H", "1D"
  std::optional<std::string> intraday_reporting; ///< "market_hours", "extended_hours", "continuous"
  std::optional<std::string> start;              ///< RFC-3339
  std::optional<std::string> end;                ///< RFC-3339
  std::optional<std::string> pnl_reset;          ///< "per_day" or "no_reset"
  std::optional<std::string> cashflow_types;     ///< comma separated activity types, or "ALL"

  std::string query() const
  {
    QueryBuilder q;
    q.add("period", period);
    q.add("timeframe", timeframe);
    q.add("intraday_reporting", intraday_reporting);
    q.add("start", start);
    q.add("end", end);
    q.add("pnl_reset", pnl_reset);
    q.add("cashflow_types", cashflow_types);
    return q.query();
  }
};

} // namespace vp
