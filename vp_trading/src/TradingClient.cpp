#include "vp/TradingClient.h"

#include <glaze/glaze.hpp>
#include <thread>

#include "vp/alpaca_constants.h"
#include "vp/json_opts.h"
#include "vp/url.h"

namespace vp {

// Named (not anonymous) namespace: glaze reflection needs types with linkage.
namespace trading_detail {

/// Alpaca's error payload: {"code":40110000,"message":"..."}
struct ApiErrorPayload
{
  std::optional<int> code;
  std::optional<std::string> message;
};

/// Minimal view of a trading-stream message: {"stream":"...","data":{...}}
struct StreamEnvelope
{
  std::string stream;
};

struct AuthData
{
  std::optional<std::string> status;
};
struct AuthEnvelope
{
  std::string stream;
  std::optional<AuthData> data;
};

struct TradeUpdateEnvelope
{
  std::string stream;
  std::optional<TradeUpdate> data;
};

} // namespace trading_detail

namespace {

using namespace trading_detail;

bool is_success(int status) { return status >= 200 && status < 300; }

} // namespace

TradingClient::TradingClient(const std::string& api_key,
                             const std::string& api_secret,
                             bool paper)
  : TradingClient(api_key, api_secret,
                  std::string(paper ? BaseURL::TRADING_PAPER : BaseURL::TRADING_LIVE),
                  paper ? "wss://paper-api.alpaca.markets/stream" : "wss://api.alpaca.markets/stream")
{}

TradingClient::TradingClient(const std::string& api_key,
                             const std::string& api_secret,
                             std::string base_url,
                             std::string stream_url)
  : m_api_key(api_key),
    m_api_secret(api_secret),
    m_base_url(std::move(base_url)),
    m_stream_url(std::move(stream_url))
{
  if (api_key.empty() || api_secret.empty())
  {
    throw std::invalid_argument("API key and secret cannot be empty");
  }
  while (!m_base_url.empty() && m_base_url.back() == '/') m_base_url.pop_back();
  m_headers = {
    {"APCA-API-KEY-ID", m_api_key},
    {"APCA-API-SECRET-KEY", m_api_secret},
    {"Content-Type", "application/json"},
    {"Accept", "application/json"}
  };
}

TradingClient::~TradingClient() { stop_trade_stream(); }

void TradingClient::set_timeouts(std::chrono::seconds connect, std::chrono::seconds transfer)
{
  m_connect_timeout = connect;
  m_transfer_timeout = transfer;
}

void TradingClient::set_retry(int max_retries, std::chrono::milliseconds initial_wait)
{
  m_max_retries = max_retries < 0 ? 0 : max_retries;
  m_retry_wait = initial_wait;
}

// ===== HTTP plumbing =====

TradingClient::Reply TradingClient::request(Method method,
                                            const std::string& path_and_query,
                                            const std::string& body)
{
  const std::string url = m_base_url + path_and_query;
  std::chrono::milliseconds wait = m_retry_wait;

  for (int attempt = 0;; ++attempt)
  {
    ix::HttpClient http;
    auto args = http.createRequest();
    args->extraHeaders = m_headers;
    args->connectTimeout = static_cast<int>(m_connect_timeout.count());
    args->transferTimeout = static_cast<int>(m_transfer_timeout.count());
    args->followRedirects = false;   // never forward credentials to another host

    ix::HttpResponsePtr resp;
    switch (method)
    {
      case Method::GET:     resp = http.get(url, args); break;
      case Method::POST:    resp = http.post(url, body, args); break;
      case Method::PATCH:   resp = http.patch(url, body, args); break;
      case Method::DELETE_: resp = http.Delete(url, args); break;
    }

    const int status = resp->statusCode;
    const bool transport_error = (status == 0);

    // Retry policy: 429 means the request was rejected before processing, so it is safe for
    // every method. Transport errors and 5xx may have been processed, so only GET retries them.
    const bool retryable =
      status == 429 ||
      (method == Method::GET && (transport_error || status == 502 || status == 503 || status == 504));

    if (retryable && attempt < m_max_retries)
    {
      std::this_thread::sleep_for(wait);
      wait *= 2;
      continue;
    }

    if (transport_error)
    {
      throw ApiError(0, 0, resp->errorMsg, "",
                     "Alpaca request failed: " + (resp->errorMsg.empty() ? resp->description : resp->errorMsg));
    }
    return {status, std::move(resp->body)};
  }
}

namespace {

[[noreturn]] void throw_api_error(const char* what, int status, const std::string& body)
{
  ApiErrorPayload p;
  (void)glz::read<vp::json_read_opts>(p, body);
  std::string msg = std::string(what) + " failed: HTTP " + std::to_string(status);
  if (p.message) msg += " - " + *p.message;
  else if (!body.empty()) msg += " - " + body.substr(0, 300);
  throw ApiError(status, p.code.value_or(0), p.message.value_or(""), body, msg);
}

} // namespace

template <class T>
T TradingClient::parse(const std::string& body, const char* what)
{
  T out;
  auto ec = glz::read<vp::json_read_opts>(out, body);
  if (ec)
  {
    throw std::runtime_error(std::string("Failed to parse ") + what + " response: " +
                             glz::format_error(ec, body));
  }
  return out;
}

// ===== Market info =====

vp::Clock TradingClient::get_clock()
{
  auto r = request(Method::GET, "/v2/clock");
  if (!is_success(r.status)) throw_api_error("get_clock", r.status, r.body);
  return parse<vp::Clock>(r.body, "clock");
}

std::vector<vp::Calendar> TradingClient::get_calendar(const GetCalendarRequest& req)
{
  auto r = request(Method::GET, "/v2/calendar" + req.query());
  if (!is_success(r.status)) throw_api_error("get_calendar", r.status, r.body);
  return parse<std::vector<vp::Calendar>>(r.body, "calendar");
}

// ===== Account =====

vp::Account TradingClient::get_account()
{
  auto r = request(Method::GET, "/v2/account");
  if (!is_success(r.status)) throw_api_error("get_account", r.status, r.body);
  return parse<vp::Account>(r.body, "account");
}

AccountConfiguration TradingClient::get_account_configurations()
{
  auto r = request(Method::GET, "/v2/account/configurations");
  if (!is_success(r.status)) throw_api_error("get_account_configurations", r.status, r.body);
  return parse<AccountConfiguration>(r.body, "account configurations");
}

AccountConfiguration TradingClient::set_account_configurations(const AccountConfiguration& config)
{
  std::string body;
  if (glz::write_json(config, body)) throw std::runtime_error("Failed to serialize account configuration");
  if (body == "{}") throw std::invalid_argument("set_account_configurations: no fields set");
  auto r = request(Method::PATCH, "/v2/account/configurations", body);
  if (!is_success(r.status)) throw_api_error("set_account_configurations", r.status, r.body);
  return parse<AccountConfiguration>(r.body, "account configurations");
}

PortfolioHistory TradingClient::get_portfolio_history(const GetPortfolioHistoryRequest& req)
{
  auto r = request(Method::GET, "/v2/account/portfolio/history" + req.query());
  if (!is_success(r.status)) throw_api_error("get_portfolio_history", r.status, r.body);
  return parse<PortfolioHistory>(r.body, "portfolio history");
}

// ===== Assets =====

std::vector<Asset> TradingClient::get_all_assets(const GetAssetsRequest& req)
{
  auto r = request(Method::GET, "/v2/assets" + req.query());
  if (!is_success(r.status)) throw_api_error("get_all_assets", r.status, r.body);
  return parse<std::vector<Asset>>(r.body, "assets");
}

std::optional<Asset> TradingClient::get_asset(const std::string& symbol_or_asset_id)
{
  auto r = request(Method::GET, "/v2/assets/" + vp::url_encode(symbol_or_asset_id));
  if (r.status == 404) return std::nullopt;
  if (!is_success(r.status)) throw_api_error("get_asset", r.status, r.body);
  return parse<Asset>(r.body, "asset");
}

// ===== Orders =====

vp::Order TradingClient::submit_order(const OrderRequest& req)
{
  req.validate();
  auto r = request(Method::POST, "/v2/orders", req.to_json());
  if (!is_success(r.status)) throw_api_error("submit_order", r.status, r.body);
  return parse<vp::Order>(r.body, "order");
}

std::vector<vp::Order> TradingClient::get_orders(const GetOrdersRequest& req)
{
  auto r = request(Method::GET, "/v2/orders" + req.query());
  if (!is_success(r.status)) throw_api_error("get_orders", r.status, r.body);
  return parse<std::vector<vp::Order>>(r.body, "orders");
}

std::vector<vp::Order> TradingClient::get_orders(const std::string& status, int limit)
{
  GetOrdersRequest req;
  req.limit = limit;
  if (!status.empty()) req.status = QueryOrderStatus_from_str(status);
  return get_orders(req);
}

std::optional<vp::Order> TradingClient::get_order_by_id(const std::string& order_id, bool nested)
{
  QueryBuilder q;
  if (nested) q.add("nested", "true");
  auto r = request(Method::GET, "/v2/orders/" + vp::url_encode(order_id) + q.query());
  if (r.status == 404) return std::nullopt;
  if (!is_success(r.status)) throw_api_error("get_order_by_id", r.status, r.body);
  return parse<vp::Order>(r.body, "order");
}

std::optional<vp::Order> TradingClient::get_order_by_client_id(const std::string& client_order_id)
{
  QueryBuilder q;
  q.add("client_order_id", client_order_id);
  auto r = request(Method::GET, "/v2/orders:by_client_order_id" + q.query());
  if (r.status == 404) return std::nullopt;
  if (!is_success(r.status)) throw_api_error("get_order_by_client_id", r.status, r.body);
  return parse<vp::Order>(r.body, "order");
}

vp::Order TradingClient::replace_order_by_id(const std::string& order_id, const ReplaceOrderRequest& req)
{
  req.validate();
  auto r = request(Method::PATCH, "/v2/orders/" + vp::url_encode(order_id), req.to_json());
  if (!is_success(r.status)) throw_api_error("replace_order_by_id", r.status, r.body);
  return parse<vp::Order>(r.body, "order");
}

void TradingClient::cancel_order_by_id(const std::string& order_id)
{
  auto r = request(Method::DELETE_, "/v2/orders/" + vp::url_encode(order_id));
  if (!is_success(r.status)) throw_api_error("cancel_order_by_id", r.status, r.body);
}

std::vector<CancelOrderResponse> TradingClient::cancel_orders()
{
  auto r = request(Method::DELETE_, "/v2/orders");
  if (!is_success(r.status)) throw_api_error("cancel_orders", r.status, r.body);
  if (r.body.empty()) return {};
  return parse<std::vector<CancelOrderResponse>>(r.body, "cancel orders");
}

vp::Order TradingClient::submit_order(const std::string& symbol, const std::string& qty, OrderSide side,
                                      OrderType type, TimeInForce time_in_force,
                                      std::optional<double> limit_price, std::optional<double> stop_price,
                                      bool extended_hours)
{
  OrderRequest req;
  req.symbol = symbol;
  req.qty = std::stod(qty);
  req.side = side;
  req.type = type;
  req.time_in_force = time_in_force;
  req.limit_price = limit_price;
  req.stop_price = stop_price;
  if (extended_hours) req.extended_hours = true;
  return submit_order(req);
}

// ===== Positions =====

std::vector<vp::Position> TradingClient::get_all_positions()
{
  auto r = request(Method::GET, "/v2/positions");
  if (!is_success(r.status)) throw_api_error("get_all_positions", r.status, r.body);
  return parse<std::vector<vp::Position>>(r.body, "positions");
}

std::optional<vp::Position> TradingClient::get_open_position(const std::string& symbol_or_asset_id)
{
  auto r = request(Method::GET, "/v2/positions/" + vp::url_encode(symbol_or_asset_id));
  if (r.status == 404) return std::nullopt;
  if (!is_success(r.status)) throw_api_error("get_open_position", r.status, r.body);
  return parse<vp::Position>(r.body, "position");
}

vp::Order TradingClient::close_position(const std::string& symbol_or_asset_id, const ClosePositionRequest& req)
{
  auto r = request(Method::DELETE_, "/v2/positions/" + vp::url_encode(symbol_or_asset_id) + req.query());
  if (!is_success(r.status)) throw_api_error("close_position", r.status, r.body);
  return parse<vp::Order>(r.body, "order");
}

std::vector<ClosePositionResponse> TradingClient::close_all_positions(bool cancel_orders)
{
  QueryBuilder q;
  if (cancel_orders) q.add("cancel_orders", "true");
  auto r = request(Method::DELETE_, "/v2/positions" + q.query());
  if (!is_success(r.status)) throw_api_error("close_all_positions", r.status, r.body);
  if (r.body.empty()) return {};
  return parse<std::vector<ClosePositionResponse>>(r.body, "close positions");
}

// ===== Trade update stream =====

void TradingClient::start_trade_updates(TradeUpdateHandler on_update, StatusHandler on_status)
{
  stop_trade_stream();
  m_on_update = std::move(on_update);
  m_on_status = std::move(on_status);
  m_on_raw = nullptr;
  start_stream();
}

void TradingClient::start_trade_stream(std::function<void(const std::string&)> on_message,
                                       std::function<void(const std::string&)> on_error)
{
  stop_trade_stream();
  m_on_update = nullptr;
  m_on_raw = std::move(on_message);
  m_on_status = [on_error](const std::string& s) {
    if (on_error && s.rfind("error", 0) == 0) on_error(s);
  };
  start_stream();
}

void TradingClient::start_stream()
{
  m_websocket = std::make_unique<ix::WebSocket>();
  m_websocket->setUrl(m_stream_url);
  m_websocket->setPingInterval(30);               // heartbeat: detects silently dead connections
  m_websocket->enableAutomaticReconnection();
  m_websocket->setMaxWaitBetweenReconnectionRetries(30 * 1000);
  m_websocket->disablePerMessageDeflate();

  m_websocket->setOnMessageCallback([this](const ix::WebSocketMessagePtr& msg) {
    switch (msg->type)
    {
      case ix::WebSocketMessageType::Open:
      {
        if (m_on_status) m_on_status("connected");
        // Runs again after every reconnect, so authentication is renewed automatically.
        std::string auth = R"({"action":"authenticate","data":{"key_id":")" + m_api_key +
                           R"(","secret_key":")" + m_api_secret + R"("}})";
        m_websocket->send(auth);
        break;
      }
      case ix::WebSocketMessageType::Message:
        handle_stream_message(msg->str);
        break;
      case ix::WebSocketMessageType::Close:
        if (m_on_status) m_on_status("disconnected");
        break;
      case ix::WebSocketMessageType::Error:
        if (m_on_status) m_on_status("error: " + msg->errorInfo.reason);
        break;
      default:
        break;
    }
  });

  m_websocket->start();
}

void TradingClient::handle_stream_message(const std::string& text)
{
  if (m_on_raw) m_on_raw(text);

  StreamEnvelope env;
  if (glz::read<vp::json_read_opts>(env, text)) return;

  if (env.stream == "trade_updates")
  {
    if (!m_on_update) return;
    TradeUpdateEnvelope te;
    if (auto ec = glz::read<vp::json_read_opts>(te, text))
    {
      if (m_on_status) m_on_status("error: unparseable trade update: " + glz::format_error(ec, text));
      return;
    }
    if (te.data) m_on_update(*te.data);
  }
  else if (env.stream == "authorization")
  {
    AuthEnvelope ae;
    if (glz::read<vp::json_read_opts>(ae, text)) return;
    const bool ok = ae.data && ae.data->status == "authorized";
    if (m_on_status) m_on_status(ok ? "authorized" : "unauthorized");
    if (ok) m_websocket->send(R"({"action":"listen","data":{"streams":["trade_updates"]}})");
  }
  else if (env.stream == "listening")
  {
    if (m_on_status) m_on_status("listening");
  }
}

void TradingClient::stop_trade_stream()
{
  if (m_websocket)
  {
    m_websocket->stop();   // synchronous
    m_websocket.reset();
  }
}

} // namespace vp
