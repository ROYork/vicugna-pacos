#pragma once
#include <glaze/glaze.hpp>
#include <optional>
#include <string>
#include <vector>
#include "vp/AssetBorrowStatus.h"
#include "vp/AssetClass.h"
#include "vp/AssetExchange.h"
#include "vp/AssetStatus.h"
#include "vp/flex_num.h"

namespace vp {

/**
 * @brief A tradable asset (see GET /v2/assets).
 */
struct Asset
{
  std::string id;                                   ///< Asset ID
  AssetClass asset_class = AssetClass::us_equity;   ///< JSON key "class"
  AssetExchange exchange = AssetExchange::EMPTY;
  std::string symbol;
  std::optional<std::string> name;
  AssetStatus status = AssetStatus::active;
  bool tradable = false;
  bool marginable = false;
  bool shortable = false;
  bool easy_to_borrow = false;
  bool fractionable = false;
  std::optional<double> min_order_size;
  std::optional<double> min_trade_increment;
  std::optional<double> price_increment;
  std::optional<double> maintenance_margin_requirement;
  std::optional<std::vector<std::string>> attributes;  ///< e.g. "ptp_no_exception", "options_enabled"
  std::optional<AssetBorrowStatus> borrow_status;
  std::optional<std::string> cusip;
  std::optional<double> margin_requirement_long;
  std::optional<double> margin_requirement_short;

  bool operator==(const Asset&) const = default;
};

} // namespace vp

template <>
struct glz::meta<vp::Asset>
{
  using T = vp::Asset;
  static constexpr auto value = object(
    "id", &T::id,
    "class", &T::asset_class,
    "exchange", &T::exchange,
    "symbol", &T::symbol,
    "name", &T::name,
    "status", &T::status,
    "tradable", &T::tradable,
    "marginable", &T::marginable,
    "shortable", &T::shortable,
    "easy_to_borrow", &T::easy_to_borrow,
    "fractionable", &T::fractionable,
    "min_order_size", vp::flex<&T::min_order_size>,
    "min_trade_increment", vp::flex<&T::min_trade_increment>,
    "price_increment", vp::flex<&T::price_increment>,
    "maintenance_margin_requirement", vp::flex<&T::maintenance_margin_requirement>,
    "attributes", &T::attributes,
    "borrow_status", &T::borrow_status,
    "cusip", &T::cusip,
    "margin_requirement_long", vp::flex<&T::margin_requirement_long>,
    "margin_requirement_short", vp::flex<&T::margin_requirement_short>
  );
};
