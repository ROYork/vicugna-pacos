#pragma once
#include <glaze/glaze.hpp>
#include "vp/flex_num.h"
#include <string>
#include <optional>
#include <vector>
#include <compare>
#include "vp/OrderType.h"
#include "vp/OrderSide.h"
#include "vp/TimeInForce.h"
#include "vp/OrderStatus.h"
#include "vp/OrderClass.h"
#include "vp/AssetClass.h"
#include "vp/PositionIntent.h"

namespace vp {

/**
 * @brief Represents an order in the Alpaca trading system
 *
 * See https://alpaca.markets/docs/api-references/trading-api/orders/
 */
struct Order
{
  std::string id = "";                              ///< Order ID
  std::string client_order_id = "";                 ///< Client-specified unique order ID
  std::string created_at = "";                      ///< Timestamp when order was created
  std::string updated_at = "";                      ///< Timestamp when order was last updated
  std::string submitted_at = "";                    ///< Timestamp when order was submitted
  std::optional<std::string> filled_at;             ///< Timestamp when order was filled
  std::optional<std::string> expired_at;            ///< Timestamp when order expired
  std::optional<std::string> canceled_at;           ///< Timestamp when order was canceled
  std::optional<std::string> failed_at;             ///< Timestamp when order failed
  std::optional<std::string> replaced_at;           ///< Timestamp when order was replaced
  std::optional<std::string> replaced_by;           ///< Order ID that replaced this order
  std::optional<std::string> replaces;              ///< Order ID that this order replaces
  AssetClass asset_class = AssetClass::us_equity;   ///< Asset class
  std::string asset_id = "";                        ///< Asset ID
  std::string symbol = "";                          ///< Symbol
  std::string qty = "0";                            ///< Quantity (as string to handle fractional shares)
  std::optional<double> notional;                   ///< Dollar amount (for fractional/notional orders)
  std::string filled_qty = "0";                     ///< Filled quantity
  std::optional<double> filled_avg_price;           ///< Average fill price
  OrderClass order_class = OrderClass::simple;      ///< Order class (simple, bracket, oco, oto)
  OrderType order_type = OrderType::market;         ///< Order type (market, limit, stop, etc.)
  OrderSide side = OrderSide::buy;                  ///< Buy or sell
  TimeInForce time_in_force = TimeInForce::day;     ///< Time in force
  std::optional<double> limit_price;                ///< Limit price (for limit orders)
  std::optional<double> stop_price;                 ///< Stop price (for stop orders)
  OrderStatus status = OrderStatus::new_;           ///< Order status
  bool extended_hours = false;                      ///< If true, eligible for execution outside regular trading hours
  std::optional<std::string> expires_at;            ///< Timestamp when order expires
  std::optional<double> trail_percent;              ///< Trailing stop percent
  std::optional<double> trail_price;                ///< Trailing stop price offset
  std::optional<double> hwm;                        ///< High-water mark for trailing stops
  std::optional<PositionIntent> position_intent;    ///< Position intent (options)
  std::optional<double> ratio_qty;                  ///< Ratio quantity (multi-leg orders)
  std::optional<std::vector<Order>> legs;           ///< Legs of multi-leg orders (bracket, oco, oto)
  std::optional<std::string> group_id;              ///< Shared by every order of a bracket/oco/oto group
  std::optional<std::string> group_role;            ///< Role in the group: entry, take_profit, stop_loss, ...
  std::optional<std::string> source;                ///< How the order was placed (e.g. "access_key")
  std::optional<std::string> origin;                ///< Who originated the order (e.g. "client")
  std::optional<std::string> cancel_requested_at;   ///< When a cancel was requested (until it is processed)

  bool operator==(const Order& other) const = default;
};

} // namespace vp

template <>
struct glz::meta<vp::Order>
{
  using T = vp::Order;
  static constexpr auto value = object(
    "id", &T::id,
    "client_order_id", &T::client_order_id,
    "created_at", &T::created_at,
    "updated_at", &T::updated_at,
    "submitted_at", &T::submitted_at,
    "filled_at", &T::filled_at,
    "expired_at", &T::expired_at,
    "canceled_at", &T::canceled_at,
    "failed_at", &T::failed_at,
    "replaced_at", &T::replaced_at,
    "replaced_by", &T::replaced_by,
    "replaces", &T::replaces,
    "asset_class", &T::asset_class,
    "asset_id", &T::asset_id,
    "symbol", &T::symbol,
    "qty", &T::qty,
    "notional", vp::flex<&T::notional>,
    "filled_qty", &T::filled_qty,
    "filled_avg_price", vp::flex<&T::filled_avg_price>,
    "order_class", &T::order_class,
    "type", &T::order_type,
    "side", &T::side,
    "time_in_force", &T::time_in_force,
    "limit_price", vp::flex<&T::limit_price>,
    "stop_price", vp::flex<&T::stop_price>,
    "status", &T::status,
    "extended_hours", &T::extended_hours,
    "expires_at", &T::expires_at,
    "trail_percent", vp::flex<&T::trail_percent>,
    "trail_price", vp::flex<&T::trail_price>,
    "hwm", vp::flex<&T::hwm>,
    "position_intent", &T::position_intent,
    "ratio_qty", vp::flex<&T::ratio_qty>,
    "legs", &T::legs,
    "group_id", &T::group_id,
    "group_role", &T::group_role,
    "source", &T::source,
    "origin", &T::origin,
    "cancel_requested_at", &T::cancel_requested_at
  );
};
