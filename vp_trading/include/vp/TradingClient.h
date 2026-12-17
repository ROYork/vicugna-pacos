#pragma once

#include <ixwebsocket/IXHttpClient.h>
#include <ixwebsocket/IXWebSocket.h>

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "vp/Account.h"
#include "vp/AccountConfiguration.h"
#include "vp/Asset.h"
#include "vp/Calendar.h"
#include "vp/Clock.h"
#include "vp/Order.h"
#include "vp/OrderRequests.h"
#include "vp/OrderResponses.h"
#include "vp/PortfolioHistory.h"
#include "vp/Position.h"
#include "vp/TradeUpdate.h"
#include "vp/TradingRequests.h"

namespace vp {

/**
 * @brief Error returned by the Alpaca API (or the transport underneath it).
 *
 * status() is the HTTP status (0 for transport failures such as a refused
 * connection or a timeout). code()/api_message() carry Alpaca's own error
 * payload ({"code":40110000,"message":"..."}) when the server sent one.
 */
class ApiError : public std::runtime_error
{
public:
  ApiError(int status, int code, std::string api_message, std::string body, const std::string& what)
    : std::runtime_error(what),
      m_status(status), m_code(code), m_api_message(std::move(api_message)), m_body(std::move(body))
  {}

  int status() const { return m_status; }
  int code() const { return m_code; }
  const std::string& api_message() const { return m_api_message; }
  const std::string& body() const { return m_body; }

  bool is_rate_limited() const { return m_status == 429; }
  bool is_unauthorized() const { return m_status == 401 || m_status == 403; }
  bool is_not_found() const { return m_status == 404; }
  /// 422: the order/request was understood but rejected (e.g. insufficient buying power)
  bool is_unprocessable() const { return m_status == 422; }

private:
  int m_status;
  int m_code;
  std::string m_api_message;
  std::string m_body;
};

/**
 * @brief REST + streaming client for the Alpaca Trading API.
 *
 * REST methods are synchronous, throw ApiError on failure, and are safe to call
 * from several threads. Idempotent requests (GET) are retried on 429/5xx and on
 * transport errors; mutating requests are retried only on 429 (rejected before
 * processing) so an order is never sent twice by accident.
 */
class TradingClient
{
public:
  /// paper=true targets the paper-trading environment.
  TradingClient(const std::string& api_key,
                const std::string& api_secret,
                bool paper = true);

  /// Explicit endpoints (for testing against a local server or the sandbox).
  TradingClient(const std::string& api_key,
                const std::string& api_secret,
                std::string base_url,
                std::string stream_url);

  ~TradingClient();
  TradingClient(const TradingClient&) = delete;
  TradingClient& operator=(const TradingClient&) = delete;

  // ===== Configuration =====

  /// Per-request network timeouts (defaults: 10 s connect, 30 s transfer).
  void set_timeouts(std::chrono::seconds connect, std::chrono::seconds transfer);
  /// Retry policy for transient failures (defaults: 3 retries, 500 ms doubling).
  void set_retry(int max_retries, std::chrono::milliseconds initial_wait);

  // ===== Market info =====

  vp::Clock get_clock();
  std::vector<vp::Calendar> get_calendar(const GetCalendarRequest& request = {});

  // ===== Account =====

  vp::Account get_account();
  AccountConfiguration get_account_configurations();
  /// Only the fields that are set are changed; returns the resulting configuration.
  AccountConfiguration set_account_configurations(const AccountConfiguration& config);
  PortfolioHistory get_portfolio_history(const GetPortfolioHistoryRequest& request = {});

  // ===== Assets =====

  std::vector<Asset> get_all_assets(const GetAssetsRequest& request = {});
  /// Symbol ("AAPL", "BTC/USD") or asset id; nullopt if unknown.
  std::optional<Asset> get_asset(const std::string& symbol_or_asset_id);

  // ===== Orders =====

  /// Validates the request, then submits it. Throws std::invalid_argument for an invalid
  /// request and ApiError for a rejected one.
  vp::Order submit_order(const OrderRequest& request);
  std::vector<vp::Order> get_orders(const GetOrdersRequest& request = {});
  std::optional<vp::Order> get_order_by_id(const std::string& order_id, bool nested = false);
  std::optional<vp::Order> get_order_by_client_id(const std::string& client_order_id);
  vp::Order replace_order_by_id(const std::string& order_id, const ReplaceOrderRequest& request);
  /// Throws ApiError (404) if the order does not exist, 422 if it is no longer cancelable.
  void cancel_order_by_id(const std::string& order_id);
  /// Cancels every open order; one entry per order with its own status.
  std::vector<CancelOrderResponse> cancel_orders();

  // ===== Positions =====

  std::vector<vp::Position> get_all_positions();
  /// Symbol or asset id; nullopt if there is no such position.
  std::optional<vp::Position> get_open_position(const std::string& symbol_or_asset_id);
  /// Liquidate all or part of a position with a market order; returns the closing order.
  vp::Order close_position(const std::string& symbol_or_asset_id,
                           const ClosePositionRequest& request = {});
  /// Liquidate every position; one entry per position with its own status.
  std::vector<ClosePositionResponse> close_all_positions(bool cancel_orders = false);

  // ===== Legacy convenience wrappers (kept for existing callers) =====

  std::vector<vp::Position> get_positions() { return get_all_positions(); }
  std::optional<vp::Position> get_position(const std::string& symbol) { return get_open_position(symbol); }
  std::vector<vp::Order> get_orders(const std::string& status, int limit = 50);
  std::optional<vp::Order> get_order(const std::string& order_id) { return get_order_by_id(order_id); }
  vp::Order submit_order(const std::string& symbol, const std::string& qty, OrderSide side,
                         OrderType type, TimeInForce time_in_force,
                         std::optional<double> limit_price = std::nullopt,
                         std::optional<double> stop_price = std::nullopt,
                         bool extended_hours = false);
  void cancel_order(const std::string& order_id) { cancel_order_by_id(order_id); }
  std::vector<CancelOrderResponse> cancel_all_orders() { return cancel_orders(); }

  // ===== Trade update stream (wss://.../stream) =====

  using TradeUpdateHandler = std::function<void(const TradeUpdate&)>;
  using StatusHandler = std::function<void(const std::string&)>;

  /**
   * Stream order lifecycle events. Connects, authenticates and listens for
   * "trade_updates"; reconnects automatically (with a ping heartbeat that
   * detects silently dead connections) and re-authenticates each time.
   * Callbacks run on the stream's worker thread. Do not call start/stop from a callback.
   *
   * on_status receives: "connected", "authorized", "listening", "unauthorized",
   * "disconnected" and "error: ...". Events can be missed while disconnected: after a
   * reconnect, reconcile with get_orders().
   */
  void start_trade_updates(TradeUpdateHandler on_update, StatusHandler on_status = nullptr);

  /// Same stream, delivering every raw JSON message instead of parsed updates.
  void start_trade_stream(std::function<void(const std::string&)> on_message,
                          std::function<void(const std::string&)> on_error = nullptr);

  void stop_trade_stream();

private:
  struct Reply { int status; std::string body; };

  enum class Method { GET, POST, PATCH, DELETE_ };

  Reply request(Method method, const std::string& path_and_query, const std::string& body = "");
  template <class T> T parse(const std::string& body, const char* what);
  void start_stream();
  void handle_stream_message(const std::string& text);

  std::string m_api_key;
  std::string m_api_secret;
  std::string m_base_url;
  std::string m_stream_url;
  ix::WebSocketHttpHeaders m_headers;

  std::chrono::seconds m_connect_timeout{10};
  std::chrono::seconds m_transfer_timeout{30};
  int m_max_retries = 3;
  std::chrono::milliseconds m_retry_wait{500};

  std::unique_ptr<ix::WebSocket> m_websocket;
  TradeUpdateHandler m_on_update;
  StatusHandler m_on_status;
  std::function<void(const std::string&)> m_on_raw;
};

} // namespace vp
