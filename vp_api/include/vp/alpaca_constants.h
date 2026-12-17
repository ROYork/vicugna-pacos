#pragma once

#include <string_view>

namespace vp {
namespace BaseURL{

constexpr std::string_view TRADING_LIVE = "https://api.alpaca.markets";
constexpr std::string_view TRADING_PAPER = "https://paper-api.alpaca.markets";

constexpr std::string_view DATA = "https://data.alpaca.markets";
constexpr std::string_view DATA_SANDBOX = "https://data.sandbox.alpaca.markets";
constexpr std::string_view MARKET_DATA_STREAM = "wss://stream.data.alpaca.markets";
constexpr std::string_view MARKET_DATA_STREAM_SANDBOX = "wss://stream.data.sandbox.alpaca.markets";

}// namespace BaseURL
} // namespace vp
