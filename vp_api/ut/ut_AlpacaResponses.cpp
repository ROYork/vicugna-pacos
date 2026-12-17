// Parsing tests using payloads shaped like real Alpaca REST responses:
// numeric values arrive as JSON strings and responses carry extra fields.
#include <gtest/gtest.h>
#include "vp/Account.h"
#include "vp/Order.h"
#include "vp/Position.h"
#include "vp/TradeEvent.h"

TEST(AlpacaResponses, AccountParsesQuotedNumbersAndIgnoresUnknownKeys)
{
  const std::string json = R"({
    "id":"904837e3-3b76-47ec-b432-046db621571b","account_number":"PA123",
    "status":"ACTIVE","crypto_status":"ACTIVE","currency":"USD",
    "buying_power":"400000.5","cash":"100000","portfolio_value":"100000",
    "multiplier":"4","daytrade_count":0,"options_buying_power":"100000",
    "options_approved_level":2,"pattern_day_trader":false,
    "created_at":"2022-01-01T00:00:00.123Z","some_future_field":{"a":1}
  })";
  auto a = vp::Account::from_json(json);
  EXPECT_DOUBLE_EQ(400000.5, a.buying_power);
  EXPECT_EQ(4, a.multiplier);
  ASSERT_TRUE(a.options_buying_power.has_value());
  EXPECT_DOUBLE_EQ(100000.0, *a.options_buying_power);
  EXPECT_EQ(2, *a.options_approved_level);
  EXPECT_FALSE(a.options_trading_level.has_value());
}

TEST(AlpacaResponses, PositionParsesQuotedNumbers)
{
  const std::string json = R"({
    "asset_id":"b0b6dd9d","symbol":"AAPL","exchange":"NASDAQ","asset_class":"us_equity",
    "asset_marginable":true,"avg_entry_price":"100.5","qty":"5","side":"long",
    "market_value":"600","cost_basis":"502.5","unrealized_pl":"97.5",
    "unrealized_plpc":"0.194","unrealized_intraday_pl":"1","unrealized_intraday_plpc":"0.001",
    "current_price":"120","lastday_price":"119","change_today":"0.008","qty_available":"5"
  })";
  vp::Position p;
  auto pec = glz::read<vp::json_read_opts>(p, json);
  ASSERT_FALSE(pec) << glz::format_error(pec, json);
  EXPECT_DOUBLE_EQ(100.5, p.avg_entry_price);
  EXPECT_DOUBLE_EQ(97.5, p.unrealized_pl);
  EXPECT_EQ(true, p.asset_marginable);
}

TEST(AlpacaResponses, OrderParsesTypeKeyQuotedPricesAndLegs)
{
  const std::string json = R"({
    "id":"o1","client_order_id":"c1","created_at":"2024-01-01T00:00:00Z",
    "updated_at":"2024-01-01T00:00:00Z","submitted_at":"2024-01-01T00:00:00Z",
    "filled_at":null,"asset_class":"us_equity","asset_id":"a1","symbol":"AAPL",
    "qty":"1.5","notional":null,"filled_qty":"0","filled_avg_price":null,
    "order_class":"bracket","type":"limit","side":"buy","time_in_force":"day",
    "limit_price":"150.25","stop_price":null,"status":"new","extended_hours":false,
    "trail_percent":null,"hwm":null,"expires_at":"2024-01-02T00:00:00Z",
    "legs":[{"id":"o2","symbol":"AAPL","type":"stop","stop_price":"140.5","status":"held"}]
  })";
  vp::Order o;
  auto ec = glz::read<vp::json_read_opts>(o, json);
  ASSERT_FALSE(ec) << glz::format_error(ec, json);
  EXPECT_EQ(vp::OrderType::limit, o.order_type);
  EXPECT_DOUBLE_EQ(150.25, *o.limit_price);
  EXPECT_FALSE(o.filled_avg_price.has_value());
  ASSERT_TRUE(o.legs.has_value());
  ASSERT_EQ(1u, o.legs->size());
  EXPECT_DOUBLE_EQ(140.5, *(*o.legs)[0].stop_price);
}

TEST(AlpacaResponses, OrderRoundTrip)
{
  vp::Order o;
  o.id = "x"; o.limit_price = 1234.5678;
  std::string out;
  ASSERT_FALSE(glz::write_json(o, out));
  vp::Order back;
  ASSERT_FALSE(glz::read<vp::json_read_opts>(back, out));
  EXPECT_EQ(o, back);
}

TEST(AlpacaResponses, EnumsWithReservedWordNamesUseWireStrings)
{
  EXPECT_EQ("\"new\"", glz::write_json(vp::OrderStatus::new_).value());
  EXPECT_EQ("\"long\"", glz::write_json(vp::PositionSide::long_).value());
  EXPECT_EQ("\"short\"", glz::write_json(vp::PositionSide::short_).value());
  EXPECT_EQ("\"new\"", glz::write_json(vp::TradeEvent::new_).value());
}
