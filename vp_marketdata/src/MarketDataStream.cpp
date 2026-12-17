#include "vp/MarketDataStream.h"
#include "vp/alpaca_constants.h"

#include <ixwebsocket/IXWebSocket.h>
#include <glaze/glaze.hpp>

#include "vp/json_opts.h"

namespace vp {

// Not in an anonymous namespace: glaze reflection needs types with linkage.
namespace stream_detail {

struct AuthMsg
{
  std::string action = "auth";
  std::string key;
  std::string secret;
};

struct SubMsg
{
  std::string action;
  std::vector<std::string> trades, quotes, bars, updatedBars, dailyBars;
};

/// Just enough of a control message to detect authentication
struct ControlMsg
{
  std::optional<std::string> T;
  std::optional<std::string> msg;
};

} // namespace stream_detail

namespace {

using namespace stream_detail;

std::vector<std::string> to_vec(const std::set<std::string>& s)
{
  return {s.begin(), s.end()};
}

void merge(std::set<std::string>& dest, const std::vector<std::string>& v)
{
  dest.insert(v.begin(), v.end());
}

void erase(std::set<std::string>& dest, const std::vector<std::string>& v)
{
  for (const auto& s : v) dest.erase(s);
}

bool empty(const SubMsg& m)
{
  return m.trades.empty() && m.quotes.empty() && m.bars.empty() &&
         m.updatedBars.empty() && m.dailyBars.empty();
}

} // namespace

MarketDataStream::MarketDataStream(std::string api_key, std::string api_secret, DataFeed feed)
  : MarketDataStream(std::move(api_key), std::move(api_secret),
                     std::string(BaseURL::MARKET_DATA_STREAM) + "/v2/" + to_str(feed))
{}

MarketDataStream::MarketDataStream(std::string api_key, std::string api_secret, std::string url)
  : m_api_key(std::move(api_key)),
    m_api_secret(std::move(api_secret)),
    m_url(std::move(url)),
    m_ws(std::make_unique<ix::WebSocket>())
{
  if (m_api_key.empty() || m_api_secret.empty())
  {
    throw std::invalid_argument("API key and secret cannot be empty");
  }
  m_ws->setUrl(m_url);
  m_ws->setPingInterval(15);
  m_ws->enableAutomaticReconnection();
  m_ws->setMaxWaitBetweenReconnectionRetries(30 * 1000);
  m_ws->disablePerMessageDeflate();
  m_ws->setOnMessageCallback([this](const ix::WebSocketMessagePtr& msg) { handle_event(*msg); });
}

MarketDataStream::~MarketDataStream() { stop(); }

void MarketDataStream::set_auto_reconnect(bool enable)
{
  if (enable) m_ws->enableAutomaticReconnection();
  else        m_ws->disableAutomaticReconnection();
}

void MarketDataStream::set_ping_interval(int seconds) { m_ws->setPingInterval(seconds > 0 ? seconds : -1); }

void MarketDataStream::set_max_reconnect_wait_ms(uint32_t ms)
{
  m_ws->setMaxWaitBetweenReconnectionRetries(ms);
}

void MarketDataStream::start() { m_ws->start(); }

void MarketDataStream::stop()
{
  m_ws->stop();   // synchronous; joins IXWebSocket's thread
  m_authenticated = false;
}

void MarketDataStream::subscribe(const StreamSubscription& sub)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  merge(m_trades, sub.trades);
  merge(m_quotes, sub.quotes);
  merge(m_bars, sub.bars);
  merge(m_updated_bars, sub.updated_bars);
  merge(m_daily_bars, sub.daily_bars);
  if (m_authenticated) send_subscription("subscribe", sub);
}

void MarketDataStream::unsubscribe(const StreamSubscription& sub)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  erase(m_trades, sub.trades);
  erase(m_quotes, sub.quotes);
  erase(m_bars, sub.bars);
  erase(m_updated_bars, sub.updated_bars);
  erase(m_daily_bars, sub.daily_bars);
  if (m_authenticated) send_subscription("unsubscribe", sub);
}

// Caller holds m_mutex.
void MarketDataStream::send_subscription(const char* action, const StreamSubscription& sub)
{
  SubMsg m{action, sub.trades, sub.quotes, sub.bars, sub.updated_bars, sub.daily_bars};
  std::string json;
  if (!glz::write_json(m, json)) m_ws->send(json);
}

void MarketDataStream::handle_event(const ix::WebSocketMessage& msg)
{
  switch (msg.type)
  {
    case ix::WebSocketMessageType::Open:
    {
      status("connected");
      AuthMsg a{"auth", m_api_key, m_api_secret};
      std::string json;
      if (!glz::write_json(a, json)) m_ws->send(json);
      break;
    }
    case ix::WebSocketMessageType::Message:
      handle_text(msg.str);
      break;
    case ix::WebSocketMessageType::Close:
      m_authenticated = false;
      status("disconnected");
      break;
    case ix::WebSocketMessageType::Error:
      m_authenticated = false;
      status("error: " + msg.errorInfo.reason);
      if (m_ws->isAutomaticReconnectionEnabled())
      {
        status("reconnecting in " + std::to_string(static_cast<long>(msg.errorInfo.wait_time)) +
               "ms (retry " + std::to_string(msg.errorInfo.retries) + ")");
      }
      break;
    default:
      break;  // Ping / Pong / Fragment: handled by IXWebSocket
  }
}

void MarketDataStream::handle_text(std::string_view msg)
{
  // Cheap prefilter so data messages are not parsed twice.
  if (msg.find("\"T\":\"success\"") != std::string_view::npos)
  {
    std::vector<ControlMsg> ctl;
    if (!glz::read<vp::json_read_opts>(ctl, msg))
    {
      for (const auto& c : ctl)
      {
        if (c.T == "success" && c.msg == "authenticated")
        {
          {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_authenticated = true;
            SubMsg m{"subscribe", to_vec(m_trades), to_vec(m_quotes), to_vec(m_bars),
                     to_vec(m_updated_bars), to_vec(m_daily_bars)};
            if (!empty(m))
            {
              std::string json;
              if (!glz::write_json(m, json)) m_ws->send(json);
            }
          }
          status("authenticated");
        }
      }
    }
  }
  if (m_on_message) m_on_message(msg);
}

} // namespace vp
