#include <gtest/gtest.h>
#include "FakeAlpaca.h"
#include "vp/TradingClient.h"

using namespace std::chrono_literals;

namespace {

constexpr const char* kFillUpdate =
  R"({"stream":"trade_updates","data":{"event":"fill","execution_id":"e1","timestamp":"2026-12-17T15:00:00Z",
      "position_qty":"10","price":"150.25","qty":"10",
      "order":{"id":"o1","symbol":"AAPL","qty":"10","filled_qty":"10","side":"buy","type":"limit",
               "status":"filled","order_class":""}}})";

} // namespace

TEST(TradingStream, AuthenticatesListensAndDeliversTypedUpdates)
{
  fake::StreamServer server;
  server.push_on_listen(kFillUpdate);
  vp::TradingClient client{"key", "secret", "http://127.0.0.1:1", server.url()};

  std::mutex m;
  std::vector<vp::TradeUpdate> updates;
  std::vector<std::string> statuses;
  client.start_trade_updates(
    [&](const vp::TradeUpdate& u) { std::lock_guard<std::mutex> l(m); updates.push_back(u); },
    [&](const std::string& s) { std::lock_guard<std::mutex> l(m); statuses.push_back(s); });

  ASSERT_TRUE(fake::wait_for([&] { std::lock_guard<std::mutex> l(m); return !updates.empty(); }));
  {
    std::lock_guard<std::mutex> l(m);
    EXPECT_EQ("fill", updates[0].event);
    EXPECT_EQ(vp::TradeEvent::fill, *updates[0].event_type());
    EXPECT_DOUBLE_EQ(150.25, *updates[0].price);
    EXPECT_EQ("o1", updates[0].order.id);
    EXPECT_EQ(vp::OrderStatus::filled, updates[0].order.status);
    ASSERT_GE(statuses.size(), 3u);
    EXPECT_EQ("connected", statuses[0]);
    EXPECT_EQ("authorized", statuses[1]);
    EXPECT_EQ("listening", statuses[2]);
  }
  client.stop_trade_stream();
}

TEST(TradingStream, ReauthenticatesAndRelistensAfterReconnect)
{
  fake::StreamServer server;
  vp::TradingClient client{"key", "secret", "http://127.0.0.1:1", server.url()};
  std::atomic<int> listening{0};
  client.start_trade_updates([](const vp::TradeUpdate&) {},
                             [&](const std::string& s) { if (s == "listening") ++listening; });

  ASSERT_TRUE(fake::wait_for([&] { return listening == 1; }));
  server.drop_all_clients();
  ASSERT_TRUE(fake::wait_for([&] { return listening == 2; }));
  EXPECT_EQ(2, server.count_received("\"authenticate\""));
  EXPECT_EQ(2, server.count_received("\"listen\""));
  EXPECT_EQ(2, server.connections());
  client.stop_trade_stream();
}

TEST(TradingStream, ReportsUnauthorizedAndDoesNotListen)
{
  fake::StreamServer server;
  server.set_valid_key("someone-else");
  vp::TradingClient client{"key", "secret", "http://127.0.0.1:1", server.url()};
  std::atomic<bool> unauthorized{false};
  client.start_trade_updates([](const vp::TradeUpdate&) {},
                             [&](const std::string& s) { if (s == "unauthorized") unauthorized = true; });
  ASSERT_TRUE(fake::wait_for([&] { return unauthorized.load(); }));
  std::this_thread::sleep_for(200ms);
  EXPECT_EQ(0, server.count_received("\"listen\""));
  client.stop_trade_stream();
}

TEST(TradingStream, RawStreamDeliversEveryMessage)
{
  fake::StreamServer server;
  server.push_on_listen(kFillUpdate);
  vp::TradingClient client{"key", "secret", "http://127.0.0.1:1", server.url()};
  std::atomic<int> raw{0};
  client.start_trade_stream([&](const std::string&) { ++raw; });
  // authorization + listening + the fill
  ASSERT_TRUE(fake::wait_for([&] { return raw == 3; }));
  client.stop_trade_stream();
}

TEST(TradingStream, StopIsPromptAndRestartable)
{
  fake::StreamServer server;
  vp::TradingClient client{"key", "secret", "http://127.0.0.1:1", server.url()};
  std::atomic<int> listening{0};
  auto status = [&](const std::string& s) { if (s == "listening") ++listening; };
  client.start_trade_updates([](const vp::TradeUpdate&) {}, status);
  ASSERT_TRUE(fake::wait_for([&] { return listening == 1; }));
  const auto t0 = std::chrono::steady_clock::now();
  client.stop_trade_stream();
  EXPECT_LT(std::chrono::steady_clock::now() - t0, 2s);

  client.start_trade_updates([](const vp::TradeUpdate&) {}, status);
  ASSERT_TRUE(fake::wait_for([&] { return listening == 2; }));
  client.stop_trade_stream();
}
