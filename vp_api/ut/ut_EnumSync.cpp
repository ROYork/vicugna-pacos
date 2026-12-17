// Wire values added to match alpaca-py v0.45.0 (and the documented trade-update events).
#include <gtest/gtest.h>
#include "vp/AccountStatus.h"
#include "vp/ActivityType.h"
#include "vp/AssetBorrowStatus.h"
#include "vp/AssetClass.h"
#include "vp/AssetExchange.h"
#include "vp/AssetStatus.h"
#include "vp/CalendarDateType.h"
#include "vp/OrderClass.h"
#include "vp/OrderGroupRole.h"
#include "vp/OrderSide.h"
#include "vp/TradeEvent.h"

TEST(EnumSync, TradeEventsRoundTrip)
{
  using vp::TradeEvent;
  for (auto e : {TradeEvent::accepted, TradeEvent::expired, TradeEvent::pending_cancel,
                 TradeEvent::pending_replace, TradeEvent::rejected, TradeEvent::replaced,
                 TradeEvent::restated, TradeEvent::done_for_day, TradeEvent::stopped,
                 TradeEvent::calculated, TradeEvent::suspended,
                 TradeEvent::order_replace_rejected, TradeEvent::order_cancel_rejected,
                 TradeEvent::trade_bust, TradeEvent::trade_correct, TradeEvent::held})
  {
    EXPECT_EQ(e, TradeEvent_from_str(to_str(e)));
  }
  EXPECT_EQ("rejected", to_str(TradeEvent::rejected));
  EXPECT_EQ("order_cancel_rejected", to_str(TradeEvent::order_cancel_rejected));
}

TEST(EnumSync, OrderSideExtras)
{
  EXPECT_EQ("sell_short", to_str(vp::OrderSide::sell_short));
  EXPECT_EQ(vp::OrderSide::sell_short_exempt, OrderSide_from_str("sell_short_exempt"));
  EXPECT_EQ(vp::OrderSide::undisclosed, OrderSide_from_str("undisclosed"));
}

TEST(EnumSync, OrderClassEmptyStringMapsToEmptyValue)
{
  // Alpaca returns "" as the order class of simple orders.
  EXPECT_EQ(vp::OrderClass::empty, OrderClass_from_json("\"\""));
  EXPECT_EQ("\"\"", to_json(vp::OrderClass::empty));
}

TEST(EnumSync, AssetExchangeEmptyIsEmptyString)
{
  EXPECT_EQ("\"\"", to_json(vp::AssetExchange::EMPTY));
  EXPECT_EQ(vp::AssetExchange::TXSE, AssetExchange_from_str("TXSE"));
  EXPECT_EQ(vp::AssetExchange::ASCX, AssetExchange_from_str("ASCX"));
}

TEST(EnumSync, AssetClassStatusAndAccountStatusAdditions)
{
  EXPECT_EQ(vp::AssetClass::us_index, AssetClass_from_str("us_index"));
  EXPECT_EQ(vp::AssetClass::crypto_perp, AssetClass_from_str("crypto_perp"));
  EXPECT_EQ(vp::AssetStatus::all, AssetStatus_from_str("all"));
  EXPECT_EQ(vp::AccountStatus::ACCOUNT_CLOSED_PENDING,
            AccountStatus_from_str("ACCOUNT_CLOSED_PENDING"));
  EXPECT_EQ("TRANS", to_str(vp::ActivityType::TRANS));
}

TEST(EnumSync, NewEnums)
{
  EXPECT_EQ(vp::OrderGroupRole::take_profit, OrderGroupRole_from_str("take_profit"));
  EXPECT_EQ("stop_loss", to_str(vp::OrderGroupRole::stop_loss));
  EXPECT_EQ(vp::AssetBorrowStatus::hard_to_borrow, AssetBorrowStatus_from_str("hard_to_borrow"));
  EXPECT_EQ(vp::CalendarDateType::SETTLEMENT, CalendarDateType_from_str("SETTLEMENT"));
  EXPECT_THROW(OrderGroupRole_from_str("nope"), std::invalid_argument);
}
