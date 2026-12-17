#pragma once
#include <glaze/glaze.hpp>
#include <optional>
#include <string>
#include "vp/DTBPCheck.h"
#include "vp/PDTCheck.h"
#include "vp/TradeConfirmationEmail.h"
#include "vp/flex_num.h"

namespace vp {

/**
 * @brief Account trading configuration (GET/PATCH /v2/account/configurations).
 *
 * When used to update, only the fields that are set are sent.
 */
struct AccountConfiguration
{
  std::optional<DTBPCheck> dtbp_check;
  std::optional<TradeConfirmationEmail> trade_confirm_email;
  std::optional<bool> suspend_trade;
  std::optional<bool> no_shorting;
  std::optional<bool> fractional_trading;
  std::optional<std::string> max_margin_multiplier;  ///< "1", "2" or "4"
  std::optional<int> max_options_trading_level;
  std::optional<PDTCheck> pdt_check;
  std::optional<bool> ptp_no_exception_entry;
  std::optional<bool> disable_overnight_trading;
  std::optional<bool> closing_transactions_only;   ///< Only allow orders that reduce positions

  bool operator==(const AccountConfiguration&) const = default;
};

} // namespace vp
