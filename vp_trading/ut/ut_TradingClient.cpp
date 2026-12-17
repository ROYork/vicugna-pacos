#include <gtest/gtest.h>
#include "FakeAlpaca.h"
#include "vp/TradingClient.h"

using namespace std::chrono_literals;

namespace {

constexpr const char* kOrderJson =
  R"({"id":"o1","client_order_id":"c1","created_at":"2026-12-17T14:00:00Z","updated_at":"2026-12-17T14:00:00Z",
      "submitted_at":"2026-12-17T14:00:00Z","asset_class":"us_equity","asset_id":"a1","symbol":"AAPL",
      "qty":"10","filled_qty":"0","order_class":"","type":"limit","side":"buy","time_in_force":"day",
      "limit_price":"150.25","status":"accepted","extended_hours":false})";

struct Fixture : ::testing::Test
{
  fake::RestServer server;
  vp::TradingClient client{"key", "secret", server.url(), "ws://127.0.0.1:1"};
  Fixture() { client.set_retry(3, 5ms); }
};

std::string header(const fake::Seen& s, const std::string& name)
{
  for (const auto& [k, v] : s.headers)
    if (strcasecmp(k.c_str(), name.c_str()) == 0) return v;
  return "";
}

} // namespace

TEST_F(Fixture, SubmitOrderSendsValidatedJsonWithCredentials)
{
  server.respond_with(200, kOrderJson);
  auto order = client.submit_order(
    vp::OrderRequest::limit("AAPL", vp::OrderSide::buy, 10, 150.25).with_client_order_id("c1"));

  auto seen = server.seen();
  ASSERT_EQ(1u, seen.size());
  EXPECT_EQ("POST", seen[0].method);
  EXPECT_EQ("/v2/orders", seen[0].uri);
  EXPECT_EQ(R"({"symbol":"AAPL","qty":10,"side":"buy","type":"limit","time_in_force":"day",)"
            R"("limit_price":150.25,"client_order_id":"c1"})", seen[0].body);
  EXPECT_EQ("key", header(seen[0], "APCA-API-KEY-ID"));
  EXPECT_EQ("secret", header(seen[0], "APCA-API-SECRET-KEY"));
  EXPECT_EQ("o1", order.id);
  EXPECT_DOUBLE_EQ(150.25, *order.limit_price);
  EXPECT_EQ(vp::OrderStatus::accepted, order.status);
}

TEST_F(Fixture, InvalidOrderNeverReachesTheServer)
{
  auto bad = vp::OrderRequest::market("AAPL", vp::OrderSide::buy, 0);
  EXPECT_THROW(client.submit_order(bad), std::invalid_argument);
  EXPECT_EQ(0u, server.count());
}

TEST_F(Fixture, ApiErrorCarriesStatusCodeAndMessage)
{
  server.respond_with(403, R"({"code":40310000,"message":"insufficient buying power"})");
  try
  {
    client.submit_order(vp::OrderRequest::market("AAPL", vp::OrderSide::buy, 1));
    FAIL() << "expected ApiError";
  }
  catch (const vp::ApiError& e)
  {
    EXPECT_EQ(403, e.status());
    EXPECT_EQ(40310000, e.code());
    EXPECT_EQ("insufficient buying power", e.api_message());
    EXPECT_TRUE(e.is_unauthorized());
    EXPECT_NE(std::string::npos, std::string(e.what()).find("insufficient buying power"));
  }
  EXPECT_EQ(1u, server.count());   // 403 is final: no retry
}

TEST_F(Fixture, GetRetriesOn429And5xxThenSucceeds)
{
  server.respond([](const fake::Seen&, int n) -> fake::Reply {
    if (n == 1) return {429, R"({"message":"rate limit"})"};
    if (n == 2) return {503, "{}"};
    return {200, R"({"timestamp":"2026-12-17T10:00:00-05:00","is_open":true,
                     "next_open":"2026-12-18T09:30:00-05:00","next_close":"2026-12-17T16:00:00-05:00"})"};
  });
  auto clk = client.get_clock();
  EXPECT_TRUE(clk.is_open);
  EXPECT_EQ(3u, server.count());
}

TEST_F(Fixture, PostIsRetriedOn429ButNeverOn5xx)
{
  // 429: rejected before processing -> safe to resend.
  server.respond([](const fake::Seen&, int n) -> fake::Reply {
    return n == 1 ? fake::Reply{429, "{}"} : fake::Reply{200, kOrderJson};
  });
  EXPECT_NO_THROW(client.submit_order(vp::OrderRequest::market("AAPL", vp::OrderSide::buy, 1)));
  EXPECT_EQ(2u, server.count());

  // 503: the order may have been accepted -> must NOT be resent (would duplicate it).
  fake::RestServer other;
  vp::TradingClient c2{"key", "secret", other.url(), "ws://127.0.0.1:1"};
  c2.set_retry(3, 5ms);
  other.respond_with(503, "{}");
  EXPECT_THROW(c2.submit_order(vp::OrderRequest::market("AAPL", vp::OrderSide::buy, 1)), vp::ApiError);
  EXPECT_EQ(1u, other.count());
}

TEST_F(Fixture, GivesUpAfterMaxRetries)
{
  server.respond_with(429, R"({"message":"slow down"})");
  try { client.get_account(); FAIL(); }
  catch (const vp::ApiError& e) { EXPECT_TRUE(e.is_rate_limited()); }
  EXPECT_EQ(4u, server.count());   // 1 try + 3 retries
}

TEST(TradingClientTransport, ConnectionRefusedIsAnApiErrorWithStatusZero)
{
  vp::TradingClient c{"key", "secret", "http://127.0.0.1:1", "ws://127.0.0.1:1"};
  c.set_retry(1, 5ms);
  c.set_timeouts(2s, 2s);
  try { c.get_account(); FAIL(); }
  catch (const vp::ApiError& e) { EXPECT_EQ(0, e.status()); }
}

TEST_F(Fixture, OrdersQueriesAndLookups)
{
  server.respond_with(200, "[]");
  vp::GetOrdersRequest g;
  g.status = vp::QueryOrderStatus::all;
  g.limit = 10;
  g.symbols = std::vector<std::string>{"AAPL", "MSFT"};
  EXPECT_TRUE(client.get_orders(g).empty());
  EXPECT_EQ("/v2/orders?status=all&limit=10&symbols=AAPL%2CMSFT", server.seen().back().uri);

  EXPECT_TRUE(client.get_orders("open", 5).empty());          // legacy overload
  EXPECT_EQ("/v2/orders?status=open&limit=5", server.seen().back().uri);

  server.respond_with(404, R"({"code":40410000,"message":"order not found"})");
  EXPECT_FALSE(client.get_order_by_client_id("my id/1").has_value());
  EXPECT_EQ("/v2/orders:by_client_order_id?client_order_id=my%20id%2F1", server.seen().back().uri);
  EXPECT_FALSE(client.get_order_by_id("zzz").has_value());
}

TEST_F(Fixture, ReplaceAndCancel)
{
  server.respond_with(200, kOrderJson);
  vp::ReplaceOrderRequest r; r.limit_price = 151.5; r.qty = 3;
  auto o = client.replace_order_by_id("o1", r);
  EXPECT_EQ("PATCH", server.seen().back().method);
  EXPECT_EQ("/v2/orders/o1", server.seen().back().uri);
  EXPECT_EQ(R"({"qty":3,"limit_price":151.5})", server.seen().back().body);
  EXPECT_EQ("o1", o.id);

  server.respond_with(204, "");
  EXPECT_NO_THROW(client.cancel_order_by_id("o1"));
  EXPECT_EQ("DELETE", server.seen().back().method);

  server.respond_with(422, R"({"code":42210000,"message":"order is not cancelable"})");
  try { client.cancel_order_by_id("o1"); FAIL(); }
  catch (const vp::ApiError& e) { EXPECT_TRUE(e.is_unprocessable()); }
}

TEST_F(Fixture, CancelAllParsesPerOrderStatuses)
{
  server.respond_with(207, R"([{"id":"o1","status":200,"body":{"id":"o1","symbol":"AAPL"}},
                               {"id":"o2","status":422,"body":{"message":"not cancelable"}}])");
  auto res = client.cancel_orders();
  ASSERT_EQ(2u, res.size());
  EXPECT_EQ(200, res[0].status);
  EXPECT_EQ(422, res[1].status);
  EXPECT_EQ("DELETE", server.seen().back().method);
  EXPECT_EQ("/v2/orders", server.seen().back().uri);
}

TEST_F(Fixture, PositionsEncodeSymbolsAndCloseWithQuantity)
{
  server.respond_with(404, R"({"message":"position does not exist"})");
  EXPECT_FALSE(client.get_open_position("BTC/USD").has_value());
  EXPECT_EQ("/v2/positions/BTC%2FUSD", server.seen().back().uri);

  server.respond_with(200, kOrderJson);
  vp::ClosePositionRequest c; c.percentage = 25;
  auto o = client.close_position("AAPL", c);
  EXPECT_EQ("DELETE", server.seen().back().method);
  EXPECT_EQ("/v2/positions/AAPL?percentage=25", server.seen().back().uri);
  EXPECT_EQ("o1", o.id);

  server.respond_with(207, R"([{"symbol":"AAPL","status":200,"body":{"id":"o9","symbol":"AAPL"}}])");
  auto all = client.close_all_positions(true);
  EXPECT_EQ("/v2/positions?cancel_orders=true", server.seen().back().uri);
  ASSERT_EQ(1u, all.size());
  EXPECT_EQ("o9", all[0].order()->id);
}

TEST_F(Fixture, AccountConfigurationPatchSendsOnlySetFields)
{
  server.respond_with(200, R"({"no_shorting":true,"fractional_trading":true,"max_margin_multiplier":"2",
                               "suspend_trade":false,"ptp_no_exception_entry":false})");
  vp::AccountConfiguration cfg;
  cfg.no_shorting = true;
  auto result = client.set_account_configurations(cfg);
  EXPECT_EQ("PATCH", server.seen().back().method);
  EXPECT_EQ(R"({"no_shorting":true})", server.seen().back().body);
  EXPECT_EQ("2", *result.max_margin_multiplier);
  EXPECT_THROW(client.set_account_configurations({}), std::invalid_argument);
}

TEST_F(Fixture, AssetsCalendarPortfolioHistory)
{
  server.respond_with(200, R"([{"id":"a","class":"us_equity","exchange":"NYSE","symbol":"IBM","status":"active",
                                "tradable":true,"marginable":true,"shortable":true,"easy_to_borrow":true,
                                "fractionable":true}])");
  vp::GetAssetsRequest ar; ar.status = vp::AssetStatus::active; ar.asset_class = vp::AssetClass::us_equity;
  auto assets = client.get_all_assets(ar);
  ASSERT_EQ(1u, assets.size());
  EXPECT_EQ("/v2/assets?status=active&asset_class=us_equity", server.seen().back().uri);

  server.respond_with(200, R"([{"date":"2026-12-17","open":"09:30","close":"16:00","settlement_date":"2026-12-18"}])");
  vp::GetCalendarRequest cr; cr.start = "2026-12-17"; cr.end = "2026-12-17";
  auto cal = client.get_calendar(cr);
  ASSERT_EQ(1u, cal.size());
  EXPECT_EQ("/v2/calendar?start=2026-12-17&end=2026-12-17", server.seen().back().uri);

  server.respond_with(200, R"({"timestamp":[1],"equity":[1.5],"profit_loss":[0],"profit_loss_pct":[0],
                               "base_value":1.5,"timeframe":"1D"})");
  vp::GetPortfolioHistoryRequest pr; pr.period = "1M"; pr.timeframe = "1D";
  auto ph = client.get_portfolio_history(pr);
  EXPECT_EQ("/v2/account/portfolio/history?period=1M&timeframe=1D", server.seen().back().uri);
  EXPECT_EQ(1u, ph.timestamp.size());
}

TEST_F(Fixture, UnknownResponseFieldsAndMalformedBodies)
{
  server.respond_with(200, R"({"id":"a","account_number":"1","status":"ACTIVE","brand_new_field":[1,2,3]})");
  EXPECT_NO_THROW(client.get_account());
  server.respond_with(200, "not json");
  EXPECT_THROW(client.get_account(), std::runtime_error);
}
