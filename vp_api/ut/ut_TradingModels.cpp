#include <gtest/gtest.h>
#include "vp/Account.h"
#include "vp/AccountConfiguration.h"
#include "vp/Asset.h"
#include "vp/Calendar.h"
#include "vp/OrderRequests.h"
#include "vp/OrderResponses.h"
#include "vp/PortfolioHistory.h"
#include "vp/TradeUpdate.h"
#include "vp/TradingRequests.h"
#include "vp/json_opts.h"

using namespace vp;

template <class T>
static T read(const std::string& json)
{
  T v;
  auto ec = glz::read<vp::json_read_opts>(v, json);
  EXPECT_FALSE(ec) << glz::format_error(ec, json);
  return v;
}

// ---------------------------------------------------------------- flex numbers

struct FlexProbe { double a = 7; std::optional<double> b; int m = 1; };
template <> struct glz::meta<FlexProbe> {
  using T = FlexProbe;
  static constexpr auto value = object("a", vp::flex<&T::a>, "b", vp::flex<&T::b>, "m", vp::flex<&T::m>);
};

TEST(FlexNum, AcceptsQuotedBareAndNull)
{
  auto p = read<FlexProbe>(R"({"a":"1.5","b":"2.25","m":"3"})");
  EXPECT_DOUBLE_EQ(1.5, p.a); EXPECT_DOUBLE_EQ(2.25, *p.b); EXPECT_EQ(3, p.m);
  p = read<FlexProbe>(R"({"a":2,"b":4.5,"m":5})");
  EXPECT_DOUBLE_EQ(2, p.a); EXPECT_DOUBLE_EQ(4.5, *p.b); EXPECT_EQ(5, p.m);
  p = read<FlexProbe>(R"({"a":null,"b":null})");
  EXPECT_DOUBLE_EQ(7, p.a);          // null leaves a plain member unchanged
  EXPECT_FALSE(p.b.has_value());
  p = read<FlexProbe>(R"({"b":""})");
  EXPECT_FALSE(p.b.has_value());
}

TEST(FlexNum, RejectsGarbage)
{
  FlexProbe p;
  EXPECT_TRUE(bool(glz::read_json(p, std::string(R"({"a":"abc"})"))));
  EXPECT_TRUE(bool(glz::read_json(p, std::string(R"({"a":"1.5x"})"))));
}

// ---------------------------------------------------------------- models

TEST(TradingModels, AccountNewFields)
{
  auto a = vp::Account::from_json(R"({"id":"x","status":"ACTIVE","buying_power":"1000",
    "effective_buying_power":"900.5","position_market_value":"250","crypto_tier":1,
    "balance_asof":"2026-12-16","intraday_adjustments":"0","pending_reg_taf_fees":"0.01",
    "unknown_new_field":true})");
  EXPECT_DOUBLE_EQ(900.5, *a.effective_buying_power);
  EXPECT_EQ(1, *a.crypto_tier);
  EXPECT_EQ("2026-12-16", *a.balance_asof);
}

TEST(TradingModels, AssetStockAndCrypto)
{
  auto s = read<Asset>(R"({"id":"b0b6dd9d","class":"us_equity","exchange":"NASDAQ","symbol":"AAPL",
    "name":"Apple Inc.","status":"active","tradable":true,"marginable":true,"shortable":true,
    "easy_to_borrow":true,"fractionable":true,"maintenance_margin_requirement":30,
    "attributes":["fractional_eh_enabled","has_options"],"cusip":"037833100"})");
  EXPECT_EQ(AssetClass::us_equity, s.asset_class);
  EXPECT_EQ(AssetExchange::NASDAQ, s.exchange);
  EXPECT_DOUBLE_EQ(30, *s.maintenance_margin_requirement);
  EXPECT_EQ(2u, s.attributes->size());

  auto c = read<Asset>(R"({"id":"x","class":"crypto","exchange":"CRYPTO","symbol":"BTC/USD",
    "status":"active","tradable":true,"marginable":false,"shortable":false,"easy_to_borrow":false,
    "fractionable":true,"min_order_size":"0.0001","min_trade_increment":"0.0001","price_increment":"1"})");
  EXPECT_EQ(AssetClass::crypto, c.asset_class);
  EXPECT_DOUBLE_EQ(0.0001, *c.min_order_size);
  EXPECT_DOUBLE_EQ(1.0, *c.price_increment);
}

TEST(TradingModels, PortfolioHistoryWithNulls)
{
  auto h = read<PortfolioHistory>(R"({"timestamp":[1700000000,1700086400],"equity":[100000.5,null],
    "profit_loss":[0,-12.5],"profit_loss_pct":[0,null],"base_value":100000,"base_value_asof":"2023-11-14",
    "timeframe":"1D"})");
  ASSERT_EQ(2u, h.timestamp.size());
  EXPECT_DOUBLE_EQ(100000.5, *h.equity[0]);
  EXPECT_FALSE(h.equity[1].has_value());
  EXPECT_DOUBLE_EQ(-12.5, *h.profit_loss[1]);
  EXPECT_EQ("1D", h.timeframe);
}

TEST(TradingModels, AccountConfigurationRoundTripOnlySendsSetFields)
{
  auto c = read<AccountConfiguration>(R"({"dtbp_check":"entry","trade_confirm_email":"all",
    "suspend_trade":false,"no_shorting":false,"fractional_trading":true,"max_margin_multiplier":"4",
    "pdt_check":"entry","ptp_no_exception_entry":false})");
  EXPECT_EQ(DTBPCheck::entry, *c.dtbp_check);
  EXPECT_EQ("4", *c.max_margin_multiplier);

  AccountConfiguration patch;
  patch.no_shorting = true;
  std::string out;
  ASSERT_FALSE(glz::write_json(patch, out));
  EXPECT_EQ(R"({"no_shorting":true})", out);
}

TEST(TradingModels, TradeUpdateFromStreamPayload)
{
  auto u = read<TradeUpdate>(R"({"event":"fill","execution_id":"e1","timestamp":"2026-12-17T15:00:00.123Z",
    "position_qty":"5","price":"179.08","qty":"5",
    "order":{"id":"o1","client_order_id":"c1","created_at":"2026-12-17T14:59:00Z","updated_at":"2026-12-17T15:00:00Z",
     "submitted_at":"2026-12-17T14:59:00Z","filled_at":"2026-12-17T15:00:00Z","asset_class":"us_equity",
     "asset_id":"a","symbol":"AAPL","qty":"5","filled_qty":"5","filled_avg_price":"179.08",
     "order_class":"","type":"market","side":"buy","time_in_force":"day","status":"filled",
     "extended_hours":false,"group_id":null}})");
  EXPECT_EQ("fill", u.event);
  EXPECT_EQ(TradeEvent::fill, *u.event_type());
  EXPECT_DOUBLE_EQ(179.08, *u.price);
  EXPECT_EQ(OrderStatus::filled, u.order.status);
  EXPECT_EQ(OrderClass::empty, u.order.order_class);
}

TEST(TradingModels, TradeUpdateEventIdOrderOriginAndHeldEvent)
{
  // Shapes observed on the live paper stream.
  auto u = read<TradeUpdate>(R"({"at":"2026-12-17T18:47:10.277332Z","event_id":"01MA2N8S656G1GXA3HNQ47CA5G",
    "event":"held","timestamp":"2026-12-17T18:47:10.28Z",
    "order":{"id":"o","symbol":"AAPL","order_class":"bracket","status":"held","group_role":"take_profit",
             "origin":"client","source":"access_key","cancel_requested_at":null,"broker_reason":null}})");
  EXPECT_EQ("01MA2N8S656G1GXA3HNQ47CA5G", *u.event_id);
  EXPECT_EQ(TradeEvent::held, *u.event_type());
  EXPECT_EQ("client", *u.order.origin);
  EXPECT_EQ("access_key", *u.order.source);
  EXPECT_EQ(OrderStatus::held, u.order.status);
}

TEST(TradingModels, UnknownTradeEventStaysAString)
{
  auto u = read<TradeUpdate>(R"({"event":"brand_new_event","order":{"id":"o"},"timestamp":"t"})");
  EXPECT_EQ("brand_new_event", u.event);
  EXPECT_FALSE(u.event_type().has_value());
}

TEST(TradingModels, CancelAllAndCloseAllResponses)
{
  auto c = read<std::vector<CancelOrderResponse>>(
    R"([{"id":"o1","status":200,"body":{"id":"o1","symbol":"AAPL","status":"pending_cancel"}},
        {"id":"o2","status":500,"body":{"message":"failed"}}])");
  ASSERT_EQ(2u, c.size());
  EXPECT_EQ(200, c[0].status);
  ASSERT_TRUE(c[0].order().has_value());
  EXPECT_EQ("AAPL", c[0].order()->symbol);
  EXPECT_FALSE(c[1].order().has_value());

  auto p = read<std::vector<ClosePositionResponse>>(
    R"([{"symbol":"AAPL","status":200,"body":{"id":"o9","symbol":"AAPL","side":"sell","status":"new"}},
        {"symbol":"TSLA","status":403,"body":{"code":40310000,"message":"insufficient qty"}}])");
  ASSERT_EQ(2u, p.size());
  EXPECT_EQ("o9", p[0].order()->id);
  EXPECT_EQ(403, *p[1].status);
}

// ---------------------------------------------------------------- calendar

TEST(Calendar, SessionTimesUseNewYorkOffset)
{
  using namespace std::chrono;
  Calendar summer; summer.date = "2025-08-18"; summer.open = "09:30"; summer.close = "16:00";
  // 09:30 EDT == 13:30Z, 16:00 EDT == 20:00Z
  EXPECT_EQ(sys_days{year{2025}/August/18} + 13h + 30min, time_point_cast<minutes>(summer.opens()));
  EXPECT_EQ(sys_days{year{2025}/August/18} + 20h, time_point_cast<minutes>(summer.closes()));

  Calendar winter; winter.date = "2025-12-01"; winter.open = "09:30"; winter.close = "13:00";
  EXPECT_EQ(sys_days{year{2025}/December/1} + 14h + 30min, time_point_cast<minutes>(winter.opens()));
  EXPECT_EQ(sys_days{year{2025}/December/1} + 18h, time_point_cast<minutes>(winter.closes()));
}

TEST(Calendar, DstBoundaries)
{
  EXPECT_EQ("-05:00", new_york_offset("2025-03-07"));  // Friday before the change
  EXPECT_EQ("-04:00", new_york_offset("2025-03-10"));  // Monday after (DST began Sun 9 Mar)
  EXPECT_EQ("-04:00", new_york_offset("2025-10-31"));
  EXPECT_EQ("-05:00", new_york_offset("2025-11-03"));  // Monday after (DST ended Sun 2 Nov)
  EXPECT_EQ("-04:00", new_york_offset("2026-03-09"));  // DST began Sun 8 Mar 2026
}

TEST(Calendar, ParsesSessionFieldsAndIgnoresUnknownKeys)
{
  auto c = Calendar::from_json(R"({"close":"16:00","date":"2025-08-18","open":"09:30",
    "session_close":"2000","session_open":"0400","settlement_date":"2025-08-19","extra":1})");
  EXPECT_EQ("0400", *c.session_open);
  EXPECT_EQ("2000", *c.session_close);
}

// ---------------------------------------------------------------- order requests

TEST(OrderRequest, MarketAndLimitJson)
{
  EXPECT_EQ(R"({"symbol":"AAPL","qty":10,"side":"buy","type":"market","time_in_force":"day"})",
            OrderRequest::market("AAPL", OrderSide::buy, 10).to_json());
  EXPECT_EQ(R"({"symbol":"AAPL","qty":2.5,"side":"sell","type":"limit","time_in_force":"gtc","limit_price":150.25})",
            OrderRequest::limit("AAPL", OrderSide::sell, 2.5, 150.25, TimeInForce::gtc).to_json());
  EXPECT_EQ(R"({"symbol":"AAPL","notional":100,"side":"buy","type":"market","time_in_force":"day"})",
            OrderRequest::market_notional("AAPL", OrderSide::buy, 100).to_json());
}

TEST(OrderRequest, BracketJson)
{
  auto r = OrderRequest::limit("AAPL", OrderSide::buy, 10, 150.0).with_bracket(160.0, 145.0, 144.5)
             .with_client_order_id("my-1");
  EXPECT_NO_THROW(r.validate());
  EXPECT_EQ(R"({"symbol":"AAPL","qty":10,"side":"buy","type":"limit","time_in_force":"day","limit_price":150,)"
            R"("client_order_id":"my-1","order_class":"bracket","take_profit":{"limit_price":160},)"
            R"("stop_loss":{"stop_price":145,"limit_price":144.5}})",
            r.to_json());
}

TEST(OrderRequest, PriceTextIsNotMangled)
{
  // Shortest round-trip formatting: what you type is what is sent.
  auto r = OrderRequest::limit("AAPL", OrderSide::buy, 1, 123.45);
  EXPECT_NE(std::string::npos, r.to_json().find("\"limit_price\":123.45}"));
}

TEST(OrderRequest, ValidationRejectsBadOrders)
{
  auto expect_bad = [](OrderRequest r) { EXPECT_THROW(r.validate(), std::invalid_argument); };
  expect_bad(OrderRequest{});                                               // no symbol/side/qty
  expect_bad(OrderRequest::market("AAPL", OrderSide::buy, 0));              // qty must be positive
  expect_bad(OrderRequest::market("AAPL", OrderSide::buy, -1));
  { auto r = OrderRequest::market("AAPL", OrderSide::buy, 1); r.notional = 5; expect_bad(r); }  // both
  { auto r = OrderRequest::limit("AAPL", OrderSide::buy, 1, 10); r.limit_price.reset(); expect_bad(r); }
  { auto r = OrderRequest::market("AAPL", OrderSide::buy, 1); r.limit_price = 5; expect_bad(r); }
  { auto r = OrderRequest::stop_limit("AAPL", OrderSide::buy, 1, 10, 11); r.stop_price.reset(); expect_bad(r); }
  { auto r = OrderRequest::market("AAPL", OrderSide::buy, 1).with_extended_hours(); expect_bad(r); }
  { auto r = OrderRequest::market("AAPL", OrderSide::buy, 1); r.order_class = OrderClass::bracket; expect_bad(r); }
  { auto r = OrderRequest::market("AAPL", OrderSide::buy, 1); r.take_profit = TakeProfitRequest{5}; expect_bad(r); }
  { auto r = OrderRequest::trailing_stop_price("AAPL", OrderSide::sell, 1, 2); r.trail_percent = 1; expect_bad(r); }
  { auto r = OrderRequest::market_notional("AAPL", OrderSide::buy, 10); r.type = OrderType::limit; r.limit_price = 5; expect_bad(r); }
  EXPECT_NO_THROW(OrderRequest::limit("AAPL", OrderSide::buy, 1, 10).with_extended_hours().validate());
  EXPECT_NO_THROW(OrderRequest::trailing_stop_percent("AAPL", OrderSide::sell, 1, 1.5).validate());
  EXPECT_NO_THROW(OrderRequest::market("AAPL", OrderSide::buy, 1).with_oto_stop_loss(9).validate());
}

TEST(OrderRequest, MlegValidation)
{
  OrderRequest r;
  r.order_class = OrderClass::mleg;
  r.qty = 1;
  r.type = OrderType::limit;
  r.limit_price = 1.0;
  r.legs = std::vector<OptionLegRequest>{{"AAPL250117C00150000", 1, OrderSide::buy, std::nullopt},
                                         {"AAPL250117C00160000", 1, OrderSide::sell, std::nullopt}};
  EXPECT_NO_THROW(r.validate());
  r.legs->push_back({"AAPL250117C00160000", 1, OrderSide::sell, std::nullopt});  // duplicate symbol
  EXPECT_THROW(r.validate(), std::invalid_argument);
  r.legs->resize(1);
  EXPECT_THROW(r.validate(), std::invalid_argument);
}

TEST(OrderRequest, ReplaceRequest)
{
  ReplaceOrderRequest r;
  EXPECT_THROW(r.validate(), std::invalid_argument);
  r.limit_price = 151.5;
  r.qty = 3;
  EXPECT_NO_THROW(r.validate());
  EXPECT_EQ(R"({"qty":3,"limit_price":151.5})", r.to_json());
}

TEST(OrderRequest, Queries)
{
  GetOrdersRequest g;
  EXPECT_EQ("", g.query());
  g.status = QueryOrderStatus::closed;
  g.limit = 100;
  g.after = "2026-12-01T00:00:00+05:00";
  g.direction = Sort::desc;
  g.nested = true;
  g.symbols = std::vector<std::string>{"AAPL", "BTC/USD"};
  g.side = OrderSide::buy;
  EXPECT_EQ("?status=closed&limit=100&after=2026-12-01T00%3A00%3A00%2B05%3A00&direction=desc"
            "&nested=true&symbols=AAPL%2CBTC%2FUSD&side=buy", g.query());

  ClosePositionRequest c; c.percentage = 50;
  EXPECT_EQ("?percentage=50", c.query());
  c.qty = 1;
  EXPECT_THROW(c.query(), std::invalid_argument);

  GetAssetsRequest a; a.status = AssetStatus::active; a.asset_class = AssetClass::crypto;
  EXPECT_EQ("?status=active&asset_class=crypto", a.query());

  GetCalendarRequest cal; cal.start = "2026-01-01"; cal.end = "2026-01-31"; cal.date_type = CalendarDateType::TRADING;
  EXPECT_EQ("?start=2026-01-01&end=2026-01-31&date_type=TRADING", cal.query());
}
