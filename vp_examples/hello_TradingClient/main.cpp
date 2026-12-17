// Read-only tour of the TradingClient (paper account). Places no orders.
#include <cstdlib>
#include <iostream>
#include <string>

#include "vp/TradingClient.h"

int main()
{
  const char* api_key = std::getenv("APCA_API_KEY_ID");
  const char* api_secret = std::getenv("APCA_API_SECRET_KEY");
  if (!api_key || !api_secret)
  {
    std::cerr << "Error: APCA_API_KEY_ID and APCA_API_SECRET_KEY environment variables must be set.\n";
    return 1;
  }

  try
  {
    vp::TradingClient client(api_key, api_secret);   // paper

    auto clk = client.get_clock();
    std::cout << "clock:    " << clk.to_json() << "\n";

    auto account = client.get_account();
    std::cout << "account:  status=" << to_str(account.status) << " equity=" << account.equity
              << " buying_power=" << account.buying_power << " cash=" << account.cash << "\n";

    auto cfg = client.get_account_configurations();
    std::cout << "config:   fractional_trading=" << cfg.fractional_trading.value_or(false)
              << " no_shorting=" << cfg.no_shorting.value_or(false)
              << " max_margin_multiplier=" << cfg.max_margin_multiplier.value_or("?") << "\n";

    vp::GetCalendarRequest cal_req;
    cal_req.start = "2026-12-14";
    cal_req.end = "2026-12-24";
    auto cal = client.get_calendar(cal_req);
    std::cout << "calendar: " << cal.size() << " sessions; first " << cal.front().date << " "
              << cal.front().open << "-" << cal.front().close << "\n";
    // Cross-check Calendar's Eastern-time conversion against the clock.
    {
      const std::string day = (clk.is_open ? clk.next_close : clk.next_open).substr(0, 10);
      auto today = client.get_calendar({.start = day, .end = day});
      if (!today.empty())
      {
        const bool same = clk.is_open ? today.front().closes() == clk.nextClose()
                                      : today.front().opens() == clk.nextOpen();
        std::cout << "          calendar " << (clk.is_open ? "close" : "open") << " matches clock: "
                  << (same ? "yes" : "NO") << "\n";
      }
    }

    for (const char* sym : {"AAPL", "BTC/USD", "NOPE123"})
    {
      auto asset = client.get_asset(sym);
      if (asset)
        std::cout << "asset:    " << asset->symbol << " class=" << to_str(asset->asset_class)
                  << " exchange=" << to_str(asset->exchange) << " tradable=" << asset->tradable
                  << " fractionable=" << asset->fractionable << "\n";
      else
        std::cout << "asset:    " << sym << " not found\n";
    }

    vp::GetAssetsRequest ar;
    ar.status = vp::AssetStatus::active;
    ar.asset_class = vp::AssetClass::crypto;
    std::cout << "assets:   " << client.get_all_assets(ar).size() << " active crypto assets\n";

    auto positions = client.get_all_positions();
    std::cout << "positions: " << positions.size() << "\n";
    for (const auto& p : positions)
      std::cout << "          " << p.symbol << " qty=" << p.qty << " mv=" << p.market_value
                << " upl=" << p.unrealized_pl << "\n";

    vp::GetOrdersRequest or_req;
    or_req.status = vp::QueryOrderStatus::all;
    or_req.limit = 5;
    auto orders = client.get_orders(or_req);
    std::cout << "orders:   " << orders.size() << " most recent\n";
    for (const auto& o : orders)
      std::cout << "          " << o.symbol << " " << to_str(o.side) << " " << to_str(o.order_type)
                << " qty=" << o.qty << " status=" << to_str(o.status) << "\n";

    vp::GetPortfolioHistoryRequest ph_req;
    ph_req.period = "1M";
    ph_req.timeframe = "1D";
    auto ph = client.get_portfolio_history(ph_req);
    std::cout << "history:  " << ph.timestamp.size() << " points, timeframe " << ph.timeframe << "\n";
  }
  catch (const vp::ApiError& e)
  {
    std::cerr << "API error (HTTP " << e.status() << ", code " << e.code() << "): " << e.what() << "\n";
    return 1;
  }
  catch (const std::exception& e)
  {
    std::cerr << "error: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
