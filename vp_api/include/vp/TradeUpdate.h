#pragma once
#include <glaze/glaze.hpp>
#include <optional>
#include <string>
#include "vp/Order.h"
#include "vp/TradeEvent.h"
#include "vp/flex_num.h"

namespace vp {

/**
 * @brief An order lifecycle event from the trading stream's "trade_updates" channel.
 */
struct TradeUpdate
{
  std::optional<std::string> event_id;    ///< Unique, ordered (ULID) id of this event: use it to de-duplicate
  std::optional<std::string> at;          ///< Server time the event was emitted
  std::string event;                      ///< e.g. "new", "fill", "partial_fill", "canceled", "rejected"
  std::optional<std::string> execution_id;
  Order order;                            ///< Order state after the event
  std::string timestamp;                  ///< RFC-3339
  std::optional<double> position_qty;     ///< Fills: resulting position size
  std::optional<double> price;            ///< Fills: execution price
  std::optional<double> qty;              ///< Fills: executed quantity

  /// The event as an enum, or nullopt for events this library does not know yet.
  std::optional<TradeEvent> event_type() const
  {
    TradeEvent e;
    const std::string json = "\"" + event + "\"";
    if (glz::read_json(e, json)) return std::nullopt;
    return e;
  }
};

} // namespace vp

template <>
struct glz::meta<vp::TradeUpdate>
{
  using T = vp::TradeUpdate;
  static constexpr auto value = object(
    "event_id", &T::event_id,
    "at", &T::at,
    "event", &T::event,
    "execution_id", &T::execution_id,
    "order", &T::order,
    "timestamp", &T::timestamp,
    "position_qty", vp::flex<&T::position_qty>,
    "price", vp::flex<&T::price>,
    "qty", vp::flex<&T::qty>
  );
};
