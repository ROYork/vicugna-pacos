#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include <memory>

#include "vp/Adjustment.h"
#include "vp/CryptoFeed.h"
#include "vp/DataFeed.h"
#include "vp/Sort.h"
#include "vp/alpaca_bars.h"
#include "vp/alpaca_market_data.h"

namespace glz { struct http_client; }

namespace vp {

/// Parameters for a historical bars request (stocks or crypto)
struct BarsRequest
{
  std::vector<std::string> symbols;          ///< e.g. {"AAPL","MSFT"} or {"BTC/USD"}
  std::string timeframe = "1Day";            ///< see vp::timeframe::minutes(5), hours(), day(), ...
  std::optional<std::string> start;          ///< RFC-3339 or YYYY-MM-DD, inclusive
  std::optional<std::string> end;            ///< RFC-3339 or YYYY-MM-DD, inclusive (default: now)
  std::optional<int> limit;                  ///< Max total bars across all symbols; unset = everything
  std::optional<Adjustment> adjustment;      ///< Stocks only (default raw)
  std::optional<DataFeed> feed;              ///< Stocks only (iex is the free feed)
  std::optional<Sort> sort;                  ///< Default asc
  std::optional<std::string> currency;       ///< Stocks only
};

/**
 * @brief REST client for the Alpaca market data API (stocks v2, crypto v1beta3).
 *
 * Methods throw std::runtime_error on transport errors, non-200 responses and
 * parse failures. Paged endpoints are followed to completion automatically.
 */
class MarketDataClient
{
public:
  MarketDataClient(const std::string& api_key,
                   const std::string& api_secret,
                   std::string base_url = "https://data.alpaca.markets");
  ~MarketDataClient();

  // ===== Stocks =====

  /// Historical bars, following next_page_token until done (or `limit` reached)
  BarResp get_stock_bars(const BarsRequest& request);

  /// Latest minute bar per symbol
  std::map<std::string, bar_t> get_stock_latest_bars(
    const std::vector<std::string>& symbols,
    std::optional<DataFeed> feed = std::nullopt);

  /// Latest trade per symbol
  std::map<std::string, Trade> get_stock_latest_trades(
    const std::vector<std::string>& symbols,
    std::optional<DataFeed> feed = std::nullopt);

  /// Latest quote per symbol
  std::map<std::string, Quote> get_stock_latest_quotes(
    const std::vector<std::string>& symbols,
    std::optional<DataFeed> feed = std::nullopt);

  /// Snapshot (latest trade/quote, minute/daily/previous-daily bar) per symbol
  std::map<std::string, Snapshot> get_stock_snapshots(
    const std::vector<std::string>& symbols,
    std::optional<DataFeed> feed = std::nullopt);

  // ===== Crypto =====

  BarResp get_crypto_bars(const BarsRequest& request, CryptoFeed loc = CryptoFeed::us);

  std::map<std::string, bar_t> get_crypto_latest_bars(
    const std::vector<std::string>& symbols, CryptoFeed loc = CryptoFeed::us);

  // ===== Helpers (public so they can be unit tested) =====

  /// Percent-encode a query component (RFC 3986 unreserved chars are kept)
  static std::string url_encode(std::string_view in);

  /// Build the query string for one page of a bars request
  static std::string build_bars_query(const BarsRequest& request,
                                      std::optional<int> page_limit,
                                      const std::optional<std::string>& page_token,
                                      bool stock);

private:
  std::string get(const std::string& path_and_query);
  BarResp get_bars_paged(const std::string& path, const BarsRequest& request, bool stock);

  std::string m_base_url;
  std::string m_api_key;
  std::string m_api_secret;
  std::unique_ptr<glz::http_client> m_http;
};

} // namespace vp
