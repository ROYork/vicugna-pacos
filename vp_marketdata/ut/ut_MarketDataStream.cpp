// MarketDataStream tests against a local fake Alpaca stream server.
#include <gtest/gtest.h>

#include <ixwebsocket/IXWebSocketServer.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "vp/MarketDataStream.h"

using namespace std::chrono_literals;

namespace {

template <class Pred>
bool wait_for(Pred p, std::chrono::milliseconds timeout = 8000ms)
{
  const auto deadline = std::chrono::steady_clock::now() + timeout;
  while (std::chrono::steady_clock::now() < deadline)
  {
    if (p()) return true;
    std::this_thread::sleep_for(10ms);
  }
  return p();
}

/// Minimal imitation of the Alpaca data stream protocol.
class FakeAlpacaServer
{
public:
  FakeAlpacaServer() : m_server(0, "127.0.0.1")
  {
    m_server.setOnClientMessageCallback(
      [this](std::shared_ptr<ix::ConnectionState>, ix::WebSocket& ws,
             const ix::WebSocketMessagePtr& msg)
      {
        if (msg->type == ix::WebSocketMessageType::Open)
        {
          ++m_connections;
          ws.send(R"([{"T":"success","msg":"connected"}])");
        }
        else if (msg->type == ix::WebSocketMessageType::Message)
        {
          std::lock_guard<std::mutex> lock(m_mutex);
          m_received.push_back(msg->str);
          if (msg->str.find("\"action\":\"auth\"") != std::string::npos)
            ws.send(R"([{"T":"success","msg":"authenticated"}])");
        }
      });
    auto [ok, err] = m_server.listen();
    if (!ok) throw std::runtime_error("fake server listen failed: " + err);
    m_server.start();
  }
  ~FakeAlpacaServer() { m_server.stop(); }

  std::string url() { return "ws://127.0.0.1:" + std::to_string(m_server.getPort()); }
  int connections() const { return m_connections; }
  void disable_pong() { m_server.disablePong(); }

  void drop_all_clients()
  {
    for (auto& c : m_server.getClients()) c->close();
  }

  int count_received(const std::string& needle)
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    int n = 0;
    for (auto& m : m_received) if (m.find(needle) != std::string::npos) ++n;
    return n;
  }

private:
  ix::WebSocketServer m_server;
  std::atomic<int> m_connections{0};
  std::mutex m_mutex;
  std::vector<std::string> m_received;
};

} // namespace

TEST(MarketDataStreamTest, AuthenticatesAndSendsSubscription)
{
  FakeAlpacaServer server;
  vp::MarketDataStream stream("key", "secret", server.url());

  std::mutex m;
  std::vector<std::string> messages;
  stream.on_message([&](std::string_view s) {
    std::lock_guard<std::mutex> lock(m);
    messages.emplace_back(s);
  });

  stream.subscribe({.trades = {"FAKEPACA"}, .bars = {"AAPL"}});  // before start
  stream.start();

  ASSERT_TRUE(wait_for([&] { return server.count_received("\"action\":\"subscribe\"") == 1; }));
  EXPECT_EQ(1, server.count_received("\"key\":\"key\",\"secret\":\"secret\""));
  EXPECT_EQ(1, server.count_received("\"trades\":[\"FAKEPACA\"]"));
  EXPECT_TRUE(stream.authenticated());
  {
    std::lock_guard<std::mutex> lock(m);
    ASSERT_GE(messages.size(), 2u);
    EXPECT_NE(std::string::npos, messages[1].find("authenticated"));
  }
  stream.stop();
}

TEST(MarketDataStreamTest, SubscribeAfterAuthenticationIsSentImmediately)
{
  FakeAlpacaServer server;
  vp::MarketDataStream stream("key", "secret", server.url());
  stream.start();
  ASSERT_TRUE(wait_for([&] { return stream.authenticated(); }));

  stream.subscribe({.quotes = {"MSFT"}});
  ASSERT_TRUE(wait_for([&] { return server.count_received("\"quotes\":[\"MSFT\"]") == 1; }));
  stream.stop();
}

TEST(MarketDataStreamTest, ReconnectsAndResubscribesAfterServerDropsConnection)
{
  FakeAlpacaServer server;
  vp::MarketDataStream stream("key", "secret", server.url());
  stream.set_max_reconnect_wait_ms(200);
  stream.subscribe({.trades = {"FAKEPACA"}});
  stream.start();

  ASSERT_TRUE(wait_for([&] { return server.count_received("\"action\":\"subscribe\"") == 1; }));
  server.drop_all_clients();

  ASSERT_TRUE(wait_for([&] { return server.count_received("\"action\":\"subscribe\"") == 2; }));
  EXPECT_EQ(2, server.connections());
  EXPECT_EQ(2, server.count_received("\"action\":\"auth\""));
  stream.stop();
}

TEST(MarketDataStreamTest, DetectsSilentlyDeadConnectionViaHeartbeat)
{
  FakeAlpacaServer server;
  server.disable_pong();                 // server stays connected but never answers pings
  vp::MarketDataStream stream("key", "secret", server.url());
  stream.set_ping_interval(1);
  stream.set_max_reconnect_wait_ms(200);
  stream.subscribe({.trades = {"FAKEPACA"}});
  stream.start();

  ASSERT_TRUE(wait_for([&] { return stream.authenticated(); }));
  // No close frame and no TCP reset: only the missing pongs reveal the problem.
  EXPECT_TRUE(wait_for([&] { return server.connections() >= 2; }, 10000ms));
  EXPECT_TRUE(wait_for([&] { return server.count_received("\"action\":\"subscribe\"") >= 2; }));
  stream.stop();
}

TEST(MarketDataStreamTest, NoReconnectWhenDisabled)
{
  FakeAlpacaServer server;
  vp::MarketDataStream stream("key", "secret", server.url());
  stream.set_auto_reconnect(false);
  stream.start();
  ASSERT_TRUE(wait_for([&] { return stream.authenticated(); }));
  server.drop_all_clients();
  std::this_thread::sleep_for(1500ms);
  EXPECT_EQ(1, server.connections());
  stream.stop();
}

TEST(MarketDataStreamTest, StopIsPromptEvenWhenServerIsUnreachable)
{
  vp::MarketDataStream stream("key", "secret", "ws://127.0.0.1:1/");
  stream.start();
  std::this_thread::sleep_for(300ms);
  const auto t0 = std::chrono::steady_clock::now();
  stream.stop();
  EXPECT_LT(std::chrono::steady_clock::now() - t0, 2000ms);
}

// Negative control for the heartbeat test above: without pings, the same dead
// connection is never noticed, so the test above really exercises the heartbeat.
TEST(MarketDataStreamTest, WithoutHeartbeatSilentlyDeadConnectionGoesUnnoticed)
{
  FakeAlpacaServer server;
  server.disable_pong();
  vp::MarketDataStream stream("key", "secret", server.url());
  stream.set_ping_interval(0);
  stream.set_max_reconnect_wait_ms(200);
  stream.start();

  ASSERT_TRUE(wait_for([&] { return stream.authenticated(); }));
  std::this_thread::sleep_for(3000ms);
  EXPECT_EQ(1, server.connections());
  EXPECT_TRUE(stream.authenticated());
  stream.stop();
}
