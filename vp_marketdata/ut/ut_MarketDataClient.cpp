#include <gtest/gtest.h>
#include "vp/MarketDataClient.h"
#include "vp/TimeFrame.h"

using vp::MarketDataClient;

TEST(MarketDataClientTest, UrlEncode)
{
  EXPECT_EQ("AAPL%2CMSFT", MarketDataClient::url_encode("AAPL,MSFT"));
  EXPECT_EQ("BTC%2FUSD", MarketDataClient::url_encode("BTC/USD"));
  EXPECT_EQ("2024-01-01T09%3A30%3A00%2B05%3A00",
            MarketDataClient::url_encode("2024-01-01T09:30:00+05:00"));
  EXPECT_EQ("a-b_c.d~e", MarketDataClient::url_encode("a-b_c.d~e"));
}

TEST(MarketDataClientTest, BuildStockBarsQuery)
{
  vp::BarsRequest r;
  r.symbols = {"AAPL", "MSFT"};
  r.timeframe = vp::timeframe::minutes(5);
  r.start = "2024-01-02";
  r.adjustment = vp::Adjustment::split;
  r.feed = vp::DataFeed::iex;
  r.sort = vp::Sort::desc;
  EXPECT_EQ("symbols=AAPL%2CMSFT&timeframe=5Min&start=2024-01-02&limit=1000"
            "&sort=desc&adjustment=split&feed=iex&page_token=abc%3D",
            MarketDataClient::build_bars_query(r, 1000, std::string("abc="), true));
}

TEST(MarketDataClientTest, CryptoQueryOmitsStockOnlyParams)
{
  vp::BarsRequest r;
  r.symbols = {"BTC/USD"};
  r.feed = vp::DataFeed::sip;
  r.adjustment = vp::Adjustment::all;
  EXPECT_EQ("symbols=BTC%2FUSD&timeframe=1Day",
            MarketDataClient::build_bars_query(r, std::nullopt, std::nullopt, false));
}

TEST(MarketDataClientTest, EmptySymbolsThrow)
{
  vp::BarsRequest r;
  EXPECT_THROW(MarketDataClient::build_bars_query(r, 1, std::nullopt, true),
               std::invalid_argument);
}

TEST(MarketDataClientTest, EmptyCredentialsThrow)
{
  EXPECT_THROW(MarketDataClient("", ""), std::invalid_argument);
}
