#include "vp/MarketDataClient.h"

#include <glaze/glaze.hpp>
#include <glaze/net/http_client.hpp>
#include <algorithm>
#include <cctype>
#include <stdexcept>

#include "vp/json_opts.h"
#include "vp/url.h"

namespace vp {

namespace {

constexpr int MAX_PAGE_LIMIT = 10000;  // Alpaca's per-request maximum

template <class T>
T parse(const std::string& body, const char* what)
{
  T out;
  auto ec = glz::read<vp::json_read_opts>(out, body);
  if (ec)
  {
    throw std::runtime_error(std::string("Failed to parse ") + what + ": " +
                             glz::format_error(ec, body));
  }
  return out;
}

void append_symbols(std::string& q, const std::vector<std::string>& symbols)
{
  std::string joined;
  for (size_t i = 0; i < symbols.size(); ++i)
  {
    if (i) joined += ',';
    joined += symbols[i];
  }
  q += "symbols=" + MarketDataClient::url_encode(joined);
}

std::string symbols_feed_query(const std::vector<std::string>& symbols,
                               std::optional<DataFeed> feed)
{
  if (symbols.empty()) throw std::invalid_argument("symbols must not be empty");
  std::string q;
  append_symbols(q, symbols);
  if (feed) q += "&feed=" + to_str(*feed);
  return q;
}

} // namespace

MarketDataClient::MarketDataClient(const std::string& api_key,
                                   const std::string& api_secret,
                                   std::string base_url)
  : m_base_url(std::move(base_url)),
    m_api_key(api_key),
    m_api_secret(api_secret),
    m_http(std::make_unique<glz::http_client>())
{
  if (api_key.empty() || api_secret.empty())
  {
    throw std::invalid_argument("API key and secret cannot be empty");
  }
  while (!m_base_url.empty() && m_base_url.back() == '/') m_base_url.pop_back();
}

MarketDataClient::~MarketDataClient() = default;

// ---------------------------------------------------------------------------

std::string MarketDataClient::url_encode(std::string_view in)
{
  return vp::url_encode(in);
}

std::string MarketDataClient::build_bars_query(const BarsRequest& r,
                                               std::optional<int> page_limit,
                                               const std::optional<std::string>& page_token,
                                               bool stock)
{
  if (r.symbols.empty()) throw std::invalid_argument("symbols must not be empty");

  std::string q;
  append_symbols(q, r.symbols);
  q += "&timeframe=" + url_encode(r.timeframe);
  if (r.start) q += "&start=" + url_encode(*r.start);
  if (r.end)   q += "&end=" + url_encode(*r.end);
  if (page_limit) q += "&limit=" + std::to_string(*page_limit);
  if (r.sort) q += "&sort=" + to_str(*r.sort);
  if (stock)
  {
    if (r.adjustment) q += "&adjustment=" + to_str(*r.adjustment);
    if (r.feed) q += "&feed=" + to_str(*r.feed);
    if (r.currency) q += "&currency=" + url_encode(*r.currency);
  }
  if (page_token) q += "&page_token=" + url_encode(*page_token);
  return q;
}

std::string MarketDataClient::get(const std::string& path_and_query)
{
  glz::http_headers headers;
  headers.set("APCA-API-KEY-ID", m_api_key);
  headers.set("APCA-API-SECRET-KEY", m_api_secret);
  headers.set("Accept", "application/json");

  auto result = m_http->get(m_base_url + path_and_query, headers);
  if (!result)
  {
    throw std::runtime_error("Market data request failed: " + result.error().message());
  }
  if (result->status_code != 200)
  {
    throw std::runtime_error("Market data request failed: HTTP " +
                             std::to_string(result->status_code) + " - " +
                             std::string(result->response_body));
  }
  return std::string(result->response_body);
}

BarResp MarketDataClient::get_bars_paged(const std::string& path,
                                         const BarsRequest& request,
                                         bool stock)
{
  BarResp all;
  std::optional<std::string> token;
  size_t total = 0;

  while (true)
  {
    std::optional<int> page_limit;
    if (request.limit)
    {
      const int remaining = *request.limit - static_cast<int>(total);
      if (remaining < 1) break;
      page_limit = std::min(remaining, MAX_PAGE_LIMIT);
    }
    else
    {
      page_limit = MAX_PAGE_LIMIT;
    }

    auto page = parse<BarResp>(
      get(path + "?" + build_bars_query(request, page_limit, token, stock)), "bars response");

    for (auto& [symbol, bars] : page.bars)
    {
      total += bars.size();
      auto& dest = all.bars[symbol];
      dest.insert(dest.end(), std::make_move_iterator(bars.begin()),
                  std::make_move_iterator(bars.end()));
    }

    if (!page.next_page_token || page.next_page_token->empty()) break;
    token = std::move(page.next_page_token);
  }
  return all;
}

// ===== Stocks =====

BarResp MarketDataClient::get_stock_bars(const BarsRequest& request)
{
  return get_bars_paged("/v2/stocks/bars", request, true);
}

std::map<std::string, bar_t> MarketDataClient::get_stock_latest_bars(
  const std::vector<std::string>& symbols, std::optional<DataFeed> feed)
{
  return parse<LatestBarsResp>(
           get("/v2/stocks/bars/latest?" + symbols_feed_query(symbols, feed)),
           "latest bars response").bars;
}

std::map<std::string, Trade> MarketDataClient::get_stock_latest_trades(
  const std::vector<std::string>& symbols, std::optional<DataFeed> feed)
{
  return parse<LatestTradesResp>(get("/v2/stocks/trades/latest?" + symbols_feed_query(symbols, feed)),
                     "latest trades response").trades;
}

std::map<std::string, Quote> MarketDataClient::get_stock_latest_quotes(
  const std::vector<std::string>& symbols, std::optional<DataFeed> feed)
{
  return parse<LatestQuotesResp>(get("/v2/stocks/quotes/latest?" + symbols_feed_query(symbols, feed)),
                     "latest quotes response").quotes;
}

std::map<std::string, Snapshot> MarketDataClient::get_stock_snapshots(
  const std::vector<std::string>& symbols, std::optional<DataFeed> feed)
{
  // The v2 snapshots endpoint returns a bare {symbol: snapshot} map.
  return parse<std::map<std::string, Snapshot>>(
    get("/v2/stocks/snapshots?" + symbols_feed_query(symbols, feed)), "snapshots response");
}

// ===== Crypto =====

BarResp MarketDataClient::get_crypto_bars(const BarsRequest& request, CryptoFeed loc)
{
  return get_bars_paged("/v1beta3/crypto/" + to_str(loc) + "/bars", request, false);
}

std::map<std::string, bar_t> MarketDataClient::get_crypto_latest_bars(
  const std::vector<std::string>& symbols, CryptoFeed loc)
{
  return parse<LatestBarsResp>(
           get("/v1beta3/crypto/" + to_str(loc) + "/latest/bars?" +
               symbols_feed_query(symbols, std::nullopt)),
           "latest crypto bars response").bars;
}

} // namespace vp
