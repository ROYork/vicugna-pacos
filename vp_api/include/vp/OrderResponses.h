#pragma once
#include <glaze/glaze.hpp>
#include <optional>
#include <string>
#include "vp/Order.h"
#include "vp/flex_num.h"
#include "vp/json_opts.h"

namespace vp {

/// One entry of the DELETE /v2/orders response (cancel all orders).
struct CancelOrderResponse
{
  std::string id;                  ///< Order ID
  int status = 0;                  ///< HTTP-style status of this cancellation (200 = canceled)
  std::optional<glz::generic> body;///< The canceled Order, or error details when status != 200
  std::optional<Order> order() const;  ///< body as an Order, when it is one
};

/// Details of a failed position close inside ClosePositionResponse.
struct FailedClosePositionDetails
{
  int code = 0;
  std::string message;
  std::optional<double> available;
  std::optional<double> existing_qty;
  std::optional<double> held_for_orders;
  std::optional<std::string> symbol;
};

/// One entry of the DELETE /v2/positions response (close all positions).
struct ClosePositionResponse
{
  std::optional<std::string> order_id;
  std::optional<int> status;       ///< HTTP-style status (200 = close order placed)
  std::optional<std::string> symbol;
  std::optional<glz::generic> body;///< The closing Order on success, or error details
  std::optional<Order> order() const;  ///< body as an Order, when it is one
};

} // namespace vp

namespace vp {
/// Re-parse a generic JSON `body` as an Order (nullopt if absent or not an order)
inline std::optional<Order> order_from_body(const std::optional<glz::generic>& body)
{
  if (!body) return std::nullopt;
  std::string json;
  if (glz::write_json(*body, json)) return std::nullopt;
  Order o;
  if (glz::read<vp::json_read_opts>(o, json) || o.id.empty()) return std::nullopt;
  return o;
}
} // namespace vp

template <>
struct glz::meta<vp::FailedClosePositionDetails>
{
  using T = vp::FailedClosePositionDetails;
  static constexpr auto value = object(
    "code", &T::code,
    "message", &T::message,
    "available", vp::flex<&T::available>,
    "existing_qty", vp::flex<&T::existing_qty>,
    "held_for_orders", vp::flex<&T::held_for_orders>,
    "symbol", &T::symbol
  );
};

inline std::optional<vp::Order> vp::CancelOrderResponse::order() const { return vp::order_from_body(body); }
inline std::optional<vp::Order> vp::ClosePositionResponse::order() const { return vp::order_from_body(body); }
