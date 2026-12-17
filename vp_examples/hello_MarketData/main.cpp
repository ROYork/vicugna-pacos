#include <chrono>
#include <cstdlib>
#include <iostream>
#include <thread>

#include "vp/MarketDataClient.h"
#include "vp/MarketDataStream.h"
#include "vp/TimeFrame.h"

int main(int argc, char** argv)
{
  const char* key = std::getenv("APCA_API_KEY_ID");
  const char* secret = std::getenv("APCA_API_SECRET_KEY");
  if (!key || !secret)
  {
    std::cerr << "APCA_API_KEY_ID and APCA_API_SECRET_KEY must be set.\n";
    return 1;
  }
  const std::string symbol = argc > 1 ? argv[1] : "AAPL";

  try
  {
    vp::MarketDataClient client(key, secret);

    vp::BarsRequest req;
    req.symbols = {symbol};
    req.timeframe = vp::timeframe::hours(1);
    req.start = "2024-12-02";
    req.end = "2024-12-06";
    req.feed = vp::DataFeed::iex;
    auto bars = client.get_stock_bars(req);
    std::cout << symbol << ": " << bars.bars[symbol].size() << " hourly bars\n";
    if (!bars.bars[symbol].empty())
      std::cout << "  first: " << bars.bars[symbol].front().to_json() << "\n";

    auto snaps = client.get_stock_snapshots({symbol}, vp::DataFeed::iex);
    if (snaps[symbol].latestTrade)
      std::cout << "latest trade: " << snaps[symbol].latestTrade->p << "\n";

    // Alpaca's test stream (symbol FAKEPACA) runs 24/7.
    vp::MarketDataStream stream(key, secret, "wss://stream.data.alpaca.markets/v2/test");
    stream.on_status([](std::string_view s) { std::cout << "[stream] " << s << "\n"; });
    int received = 0;
    stream.on_message([&](std::string_view m) {
      if (received++ < 5) std::cout << "[msg] " << m.substr(0, 160) << "\n";
    });
    stream.subscribe({.trades = {"FAKEPACA"}, .bars = {"FAKEPACA"}});
    stream.start();
    std::this_thread::sleep_for(std::chrono::seconds(8));
    stream.stop();
    std::cout << "received " << received << " messages\n";
  }
  catch (const std::exception& e)
  {
    std::cerr << "error: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
