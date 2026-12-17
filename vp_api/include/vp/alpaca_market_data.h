#pragma once
/**
 * Market data models for the v2 stock endpoints and v1beta3 crypto endpoints.
 *
 * Numeric fields arrive as bare JSON numbers on these endpoints (unlike the
 * trading API). Every field except the timestamp is optional because the
 * server omits fields that don't apply, and crypto/stock payloads differ.
 */
#include <glaze/glaze.hpp>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include "vp/alpaca_bars.h"
#include "vp/json_opts.h"

namespace vp {

/// A single quote (NBBO for stocks; bid/ask for crypto)
struct Quote
{
  std::string t{};                          ///< Timestamp (RFC-3339)
  std::optional<std::string> ax;            ///< Ask exchange (stocks)
  double ap = 0.0;                          ///< Ask price
  double as = 0.0;                          ///< Ask size
  std::optional<std::string> bx;            ///< Bid exchange (stocks)
  double bp = 0.0;                          ///< Bid price
  double bs = 0.0;                          ///< Bid size
  std::optional<std::vector<std::string>> c;///< Condition flags (stocks)
  std::optional<std::string> z;             ///< Tape (stocks)

  bool operator==(const Quote&) const = default;
};

/// A single trade
struct Trade
{
  std::string t{};                          ///< Timestamp (RFC-3339)
  std::optional<std::string> x;             ///< Exchange (stocks)
  double p = 0.0;                           ///< Price
  double s = 0.0;                           ///< Size
  std::optional<std::vector<std::string>> c;///< Condition flags (stocks)
  std::optional<uint64_t> i;                ///< Trade ID
  std::optional<std::string> z;             ///< Tape (stocks)
  std::optional<std::string> tks;           ///< Taker side (crypto)

  bool operator==(const Trade&) const = default;
};

/// Snapshot of the latest trade, quote and bars for one symbol
struct Snapshot
{
  std::optional<Trade> latestTrade;
  std::optional<Quote> latestQuote;
  std::optional<bar_t> minuteBar;
  std::optional<bar_t> dailyBar;
  std::optional<bar_t> prevDailyBar;
};

/// Response of the "latest bars" endpoints
struct LatestBarsResp
{
  std::map<std::string, bar_t> bars;
};

/// Response of the "latest trades" endpoints
struct LatestTradesResp
{
  std::map<std::string, Trade> trades;
};

/// Response of the "latest quotes" endpoints
struct LatestQuotesResp
{
  std::map<std::string, Quote> quotes;
};

} // namespace vp
