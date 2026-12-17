#pragma once
#include <glaze/glaze.hpp>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include <cstdint>

namespace vp {

/**
 * @brief Equity / profit-loss time series of the account (GET /v2/account/portfolio/history).
 * The vectors are parallel: element i of each describes timestamp[i]. Individual
 * entries can be null (empty optional) for periods without data.
 */
struct PortfolioHistory
{
  std::vector<int64_t> timestamp;                   ///< Unix seconds
  std::vector<std::optional<double>> equity;
  std::vector<std::optional<double>> profit_loss;
  std::vector<std::optional<double>> profit_loss_pct;
  std::optional<double> base_value;                 ///< Equity baseline for profit_loss
  std::optional<std::string> base_value_asof;       ///< YYYY-MM-DD of the baseline close
  std::string timeframe;                            ///< e.g. "1D", "15Min"
  std::optional<std::map<std::string, std::vector<double>>> cashflow;  ///< By activity type
};

} // namespace vp
