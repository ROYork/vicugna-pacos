#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "vp/DataFeed.h"

namespace ix { class WebSocket; struct WebSocketMessage; }

namespace vp {

/// Channels/symbols for the market data stream. "*" subscribes to everything.
struct StreamSubscription
{
  std::vector<std::string> trades;
  std::vector<std::string> quotes;
  std::vector<std::string> bars;          ///< minute bars
  std::vector<std::string> updated_bars;  ///< minute bars, corrected after late trades
  std::vector<std::string> daily_bars;
};

/**
 * @brief Real-time market data stream (wss://stream.data.alpaca.markets/v2/{feed}).
 *
 * Built on IXWebSocket: it connects, authenticates and (re)subscribes, and
 * reconnects with exponential backoff when the connection drops. A client ping
 * heartbeat detects connections that die silently (no pong -> closed ->
 * reconnect). Callbacks run on IXWebSocket's worker thread; keep them short.
 * Do not call start()/stop() from inside a callback.
 *
 * Messages are delivered as the raw JSON text Alpaca sends: an array of
 * objects discriminated by "T" ("b" bar, "t" trade, "q" quote, "d" daily bar,
 * "u" updated bar, "success", "subscription", "error").
 */
class MarketDataStream
{
public:
  using MessageHandler = std::function<void(std::string_view json_array)>;
  using StatusHandler  = std::function<void(std::string_view status)>;

  /// Connect to wss://stream.data.alpaca.markets/v2/{feed}
  MarketDataStream(std::string api_key, std::string api_secret,
                   DataFeed feed = DataFeed::iex);

  /// Connect to an explicit URL (e.g. "wss://stream.data.alpaca.markets/v2/test")
  MarketDataStream(std::string api_key, std::string api_secret, std::string url);

  ~MarketDataStream();
  MarketDataStream(const MarketDataStream&) = delete;
  MarketDataStream& operator=(const MarketDataStream&) = delete;

  /// Set before start(). Called for every message received.
  void on_message(MessageHandler h) { m_on_message = std::move(h); }
  /// Set before start(). Connection lifecycle: "connected", "authenticated",
  /// "disconnected", "reconnecting in Ns", "error: ...".
  void on_status(StatusHandler h) { m_on_status = std::move(h); }

  /// Reconnect automatically after a drop (default true). Set before start().
  void set_auto_reconnect(bool enable);

  /// Seconds between heartbeat pings; the connection is dropped (and re-established)
  /// when a ping goes unanswered. 0 disables. Default 15. Set before start().
  void set_ping_interval(int seconds);

  /// Longest wait between reconnection attempts in ms (default 30000). Set before start().
  void set_max_reconnect_wait_ms(uint32_t ms);

  /// Add to the subscription. Safe before or after start(); it is replayed on every reconnect.
  void subscribe(const StreamSubscription& sub);
  void unsubscribe(const StreamSubscription& sub);

  void start();
  void stop();
  bool authenticated() const { return m_authenticated; }

private:
  void handle_event(const ix::WebSocketMessage& msg);
  void handle_text(std::string_view msg);
  void send_subscription(const char* action, const StreamSubscription& sub);
  void status(std::string_view s) { if (m_on_status) m_on_status(s); }

  std::string m_api_key, m_api_secret, m_url;
  MessageHandler m_on_message;
  StatusHandler m_on_status;

  std::unique_ptr<ix::WebSocket> m_ws;
  std::atomic<bool> m_authenticated{false};
  std::mutex m_mutex;                       ///< guards the subscription sets
  std::set<std::string> m_trades, m_quotes, m_bars, m_updated_bars, m_daily_bars;
};

} // namespace vp
