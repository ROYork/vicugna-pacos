#pragma once
/**
 * Request models for placing and managing orders.
 *
 *   // buy 10 AAPL at 150.25 with a 160.00 take-profit and a 145.00 stop-loss
 *   auto req = vp::OrderRequest::limit("AAPL", vp::OrderSide::buy, 10, 150.25)
 *                .with_bracket(160.0, 145.0);
 *   client.submit_order(req);
 *
 * Requests are validated client-side (validate()) so that obviously invalid
 * orders never leave the process; submit_order() calls validate() for you.
 */
#include <glaze/glaze.hpp>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "vp/OrderClass.h"
#include "vp/OrderSide.h"
#include "vp/OrderType.h"
#include "vp/PositionIntent.h"
#include "vp/QueryOrderStatus.h"
#include "vp/Sort.h"
#include "vp/TimeInForce.h"
#include "vp/AssetClass.h"
#include "vp/url.h"

namespace vp {

/// Take-profit leg of a bracket/oco/oto order
struct TakeProfitRequest
{
  double limit_price = 0.0;
};

/// Stop-loss leg of a bracket/oco/oto order. A limit_price makes it a stop-limit.
struct StopLossRequest
{
  double stop_price = 0.0;
  std::optional<double> limit_price;
};

/// One leg of a multi-leg (mleg) options order
struct OptionLegRequest
{
  std::string symbol;
  int ratio_qty = 1;
  std::optional<OrderSide> side;
  std::optional<PositionIntent> position_intent;
};

/// Body of POST /v2/orders
struct OrderRequest
{
  std::optional<std::string> symbol;          ///< Required except for mleg orders
  std::optional<double> qty;                  ///< Shares/contracts/coins (qty XOR notional)
  std::optional<double> notional;             ///< Dollar amount; market orders only
  std::optional<OrderSide> side;
  OrderType type = OrderType::market;
  TimeInForce time_in_force = TimeInForce::day;
  std::optional<double> limit_price;
  std::optional<double> stop_price;
  std::optional<double> trail_price;          ///< Trailing stop: dollar offset
  std::optional<double> trail_percent;        ///< Trailing stop: percent offset
  std::optional<bool> extended_hours;         ///< Limit + day orders only
  std::optional<std::string> client_order_id; ///< Your own unique id (up to 128 chars)
  std::optional<OrderClass> order_class;
  std::optional<TakeProfitRequest> take_profit;
  std::optional<StopLossRequest> stop_loss;
  std::optional<std::vector<OptionLegRequest>> legs;
  std::optional<PositionIntent> position_intent;

  // ---- Factories -----------------------------------------------------------

  static OrderRequest market(std::string symbol, OrderSide side, double qty,
                             TimeInForce tif = TimeInForce::day)
  {
    OrderRequest r;
    r.symbol = std::move(symbol); r.side = side; r.qty = qty;
    r.type = OrderType::market; r.time_in_force = tif;
    return r;
  }

  /// Market order for a dollar amount (fractional shares)
  static OrderRequest market_notional(std::string symbol, OrderSide side, double notional,
                                      TimeInForce tif = TimeInForce::day)
  {
    OrderRequest r;
    r.symbol = std::move(symbol); r.side = side; r.notional = notional;
    r.type = OrderType::market; r.time_in_force = tif;
    return r;
  }

  static OrderRequest limit(std::string symbol, OrderSide side, double qty, double limit_price,
                            TimeInForce tif = TimeInForce::day)
  {
    OrderRequest r;
    r.symbol = std::move(symbol); r.side = side; r.qty = qty;
    r.type = OrderType::limit; r.limit_price = limit_price; r.time_in_force = tif;
    return r;
  }

  static OrderRequest stop(std::string symbol, OrderSide side, double qty, double stop_price,
                           TimeInForce tif = TimeInForce::day)
  {
    OrderRequest r;
    r.symbol = std::move(symbol); r.side = side; r.qty = qty;
    r.type = OrderType::stop; r.stop_price = stop_price; r.time_in_force = tif;
    return r;
  }

  static OrderRequest stop_limit(std::string symbol, OrderSide side, double qty,
                                 double stop_price, double limit_price,
                                 TimeInForce tif = TimeInForce::day)
  {
    OrderRequest r;
    r.symbol = std::move(symbol); r.side = side; r.qty = qty;
    r.type = OrderType::stop_limit; r.stop_price = stop_price; r.limit_price = limit_price;
    r.time_in_force = tif;
    return r;
  }

  static OrderRequest trailing_stop_price(std::string symbol, OrderSide side, double qty,
                                          double trail_price, TimeInForce tif = TimeInForce::day)
  {
    OrderRequest r;
    r.symbol = std::move(symbol); r.side = side; r.qty = qty;
    r.type = OrderType::trailing_stop; r.trail_price = trail_price; r.time_in_force = tif;
    return r;
  }

  static OrderRequest trailing_stop_percent(std::string symbol, OrderSide side, double qty,
                                            double trail_percent, TimeInForce tif = TimeInForce::day)
  {
    OrderRequest r;
    r.symbol = std::move(symbol); r.side = side; r.qty = qty;
    r.type = OrderType::trailing_stop; r.trail_percent = trail_percent; r.time_in_force = tif;
    return r;
  }

  // ---- Builders (return a modified copy) -----------------------------------

  /// Bracket: this entry order plus a take-profit and a stop-loss exit (OCO between the exits).
  [[nodiscard]] OrderRequest with_bracket(double take_profit_limit, double stop_loss_stop,
                                          std::optional<double> stop_loss_limit = std::nullopt) const
  {
    OrderRequest r = *this;
    r.order_class = OrderClass::bracket;
    r.take_profit = TakeProfitRequest{take_profit_limit};
    r.stop_loss = StopLossRequest{stop_loss_stop, stop_loss_limit};
    return r;
  }

  /// One-triggers-other with a stop-loss exit
  [[nodiscard]] OrderRequest with_oto_stop_loss(double stop_price,
                                                std::optional<double> limit_price = std::nullopt) const
  {
    OrderRequest r = *this;
    r.order_class = OrderClass::oto;
    r.stop_loss = StopLossRequest{stop_price, limit_price};
    return r;
  }

  /// One-triggers-other with a take-profit exit
  [[nodiscard]] OrderRequest with_oto_take_profit(double limit_price) const
  {
    OrderRequest r = *this;
    r.order_class = OrderClass::oto;
    r.take_profit = TakeProfitRequest{limit_price};
    return r;
  }

  /// One-cancels-other exit pair for an existing position (use with a limit order
  /// whose limit_price equals take_profit_limit).
  [[nodiscard]] OrderRequest with_oco(double take_profit_limit, double stop_loss_stop,
                                      std::optional<double> stop_loss_limit = std::nullopt) const
  {
    OrderRequest r = *this;
    r.order_class = OrderClass::oco;
    r.take_profit = TakeProfitRequest{take_profit_limit};
    r.stop_loss = StopLossRequest{stop_loss_stop, stop_loss_limit};
    return r;
  }

  [[nodiscard]] OrderRequest with_client_order_id(std::string id) const
  {
    OrderRequest r = *this; r.client_order_id = std::move(id); return r;
  }

  [[nodiscard]] OrderRequest with_extended_hours(bool on = true) const
  {
    OrderRequest r = *this; r.extended_hours = on; return r;
  }

  // ---- Validation / serialization -----------------------------------------

  /// Throws std::invalid_argument describing the first problem found.
  void validate() const
  {
    auto bad = [](const std::string& m) { throw std::invalid_argument("OrderRequest: " + m); };
    auto positive = [&](const std::optional<double>& v, const char* name) {
      if (v && !(*v > 0.0)) bad(std::string(name) + " must be positive");
    };
    positive(qty, "qty"); positive(notional, "notional");
    positive(limit_price, "limit_price"); positive(stop_price, "stop_price");
    positive(trail_price, "trail_price"); positive(trail_percent, "trail_percent");

    const bool mleg = order_class && *order_class == OrderClass::mleg;
    if (mleg)
    {
      if (!qty) bad("qty is required for mleg orders");
      if (notional) bad("notional is not allowed for mleg orders");
      if (!legs || legs->size() < 2 || legs->size() > 4) bad("mleg orders need 2 to 4 legs");
      std::set<std::string> seen;
      for (const auto& l : *legs)
        if (!seen.insert(l.symbol).second) bad("mleg legs must have unique symbols");
    }
    else
    {
      if (!symbol || symbol->empty()) bad("symbol is required");
      if (!side) bad("side is required");
      if (legs) bad("legs are only allowed for mleg orders");
      if (qty.has_value() == notional.has_value()) bad("exactly one of qty or notional must be set");
    }

    if (notional && type != OrderType::market) bad("notional is only supported for market orders");

    switch (type)
    {
      case OrderType::market:
        if (limit_price || stop_price || trail_price || trail_percent)
          bad("market orders take no limit/stop/trail prices");
        break;
      case OrderType::limit:
        if (!limit_price) bad("limit orders require limit_price");
        if (stop_price || trail_price || trail_percent) bad("limit orders take no stop/trail prices");
        break;
      case OrderType::stop:
        if (!stop_price) bad("stop orders require stop_price");
        if (limit_price || trail_price || trail_percent) bad("stop orders take no limit/trail prices");
        break;
      case OrderType::stop_limit:
        if (!stop_price || !limit_price) bad("stop_limit orders require stop_price and limit_price");
        if (trail_price || trail_percent) bad("stop_limit orders take no trail prices");
        break;
      case OrderType::trailing_stop:
        if (trail_price.has_value() == trail_percent.has_value())
          bad("trailing_stop orders require exactly one of trail_price or trail_percent");
        if (limit_price || stop_price) bad("trailing_stop orders take no limit/stop prices");
        break;
      default:
        break;
    }

    if (extended_hours.value_or(false) &&
        (type != OrderType::limit || time_in_force != TimeInForce::day))
      bad("extended_hours requires a limit order with time_in_force=day");

    if (order_class)
    {
      switch (*order_class)
      {
        case OrderClass::bracket:
        case OrderClass::oco:
          if (!take_profit || !stop_loss) bad("bracket and oco orders require take_profit and stop_loss");
          break;
        case OrderClass::oto:
          if (!take_profit && !stop_loss) bad("oto orders require take_profit or stop_loss");
          break;
        default:
          break;
      }
      if (*order_class == OrderClass::bracket && type != OrderType::market && type != OrderType::limit)
        bad("bracket entry orders must be market or limit");
    }
    else if (take_profit || stop_loss)
    {
      bad("take_profit/stop_loss require an order_class (bracket, oco or oto)");
    }
    if (take_profit) positive(take_profit->limit_price, "take_profit.limit_price");
    if (stop_loss)
    {
      positive(stop_loss->stop_price, "stop_loss.stop_price");
      positive(stop_loss->limit_price, "stop_loss.limit_price");
    }
  }

  /// JSON request body (unset fields are omitted)
  std::string to_json() const
  {
    std::string out;
    if (auto ec = glz::write_json(*this, out))
      throw std::runtime_error("OrderRequest: JSON serialization failed");
    return out;
  }
};

/// Body of PATCH /v2/orders/{id}. Only set fields are changed.
struct ReplaceOrderRequest
{
  std::optional<double> qty;
  std::optional<TimeInForce> time_in_force;
  std::optional<double> limit_price;
  std::optional<double> stop_price;
  std::optional<double> trail;                 ///< New trail amount (price or percent) for trailing stops
  std::optional<std::string> client_order_id;  ///< New client_order_id for the replacement

  void validate() const
  {
    if (!qty && !time_in_force && !limit_price && !stop_price && !trail && !client_order_id)
      throw std::invalid_argument("ReplaceOrderRequest: at least one field must be set");
    for (const auto& v : {qty, limit_price, stop_price, trail})
      if (v && !(*v > 0.0)) throw std::invalid_argument("ReplaceOrderRequest: values must be positive");
  }
  std::string to_json() const
  {
    std::string out;
    if (glz::write_json(*this, out)) throw std::runtime_error("ReplaceOrderRequest: JSON serialization failed");
    return out;
  }
};

/// Query of GET /v2/orders
struct GetOrdersRequest
{
  std::optional<QueryOrderStatus> status;      ///< open (default on the server), closed, all
  std::optional<int> limit;                    ///< 1..500 (server default 50)
  std::optional<std::string> after;            ///< RFC-3339: orders submitted after
  std::optional<std::string> until;            ///< RFC-3339: orders submitted before
  std::optional<Sort> direction;
  std::optional<bool> nested;                  ///< Roll multi-leg orders up under their parent
  std::optional<std::vector<std::string>> symbols;
  std::optional<OrderSide> side;
  std::optional<AssetClass> asset_class;

  std::string query() const
  {
    QueryBuilder q;
    if (status) q.add("status", to_str(*status));
    q.add("limit", limit);
    q.add("after", after);
    q.add("until", until);
    if (direction) q.add("direction", to_str(*direction));
    q.add_bool("nested", nested);
    if (symbols && !symbols->empty())
    {
      std::string joined;
      for (size_t i = 0; i < symbols->size(); ++i) joined += (i ? "," : "") + (*symbols)[i];
      q.add("symbols", joined);
    }
    if (side) q.add("side", to_str(*side));
    if (asset_class) q.add("asset_class", to_str(*asset_class));
    return q.query();
  }
};

} // namespace vp
