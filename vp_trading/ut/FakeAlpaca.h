#pragma once
// Local stand-ins for Alpaca's REST and trading-stream servers, so the client can be
// tested without credentials, network access or an account.
#include <ixwebsocket/IXHttpServer.h>
#include <ixwebsocket/IXWebSocketServer.h>

#include <atomic>
#include <chrono>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace fake {

template <class Pred>
inline bool wait_for(Pred p, std::chrono::milliseconds timeout = std::chrono::milliseconds(8000))
{
  const auto deadline = std::chrono::steady_clock::now() + timeout;
  while (std::chrono::steady_clock::now() < deadline)
  {
    if (p()) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  return p();
}

struct Seen
{
  std::string method, uri, body;
  ix::WebSocketHttpHeaders headers;
};

struct Reply
{
  int status = 200;
  std::string body = "{}";
};

class RestServer
{
public:
  using Handler = std::function<Reply(const Seen&, int call_number)>;

  RestServer() : m_server(0, "127.0.0.1")
  {
    m_server.setOnConnectionCallback(
      [this](ix::HttpRequestPtr req, std::shared_ptr<ix::ConnectionState>) -> ix::HttpResponsePtr {
        Seen s{req->method, req->uri, req->body, req->headers};
        int n;
        Reply r;
        {
          std::lock_guard<std::mutex> lock(m_mutex);
          m_seen.push_back(s);
          n = static_cast<int>(m_seen.size());
          r = m_handler ? m_handler(s, n) : Reply{};
        }
        ix::WebSocketHttpHeaders h;
        h["Content-Type"] = "application/json";
        return std::make_shared<ix::HttpResponse>(r.status, "", ix::HttpErrorCode::Ok, h, r.body);
      });
    auto [ok, err] = m_server.listen();
    if (!ok) throw std::runtime_error("fake REST server failed: " + err);
    m_server.start();
  }
  ~RestServer() { m_server.stop(); }

  std::string url() { return "http://127.0.0.1:" + std::to_string(m_server.getPort()); }
  void respond(Handler h) { std::lock_guard<std::mutex> l(m_mutex); m_handler = std::move(h); }
  void respond_with(int status, std::string body)
  {
    respond([=](const Seen&, int) { return Reply{status, body}; });
  }
  std::vector<Seen> seen() { std::lock_guard<std::mutex> l(m_mutex); return m_seen; }
  size_t count() { std::lock_guard<std::mutex> l(m_mutex); return m_seen.size(); }

private:
  ix::HttpServer m_server;
  std::mutex m_mutex;
  Handler m_handler;
  std::vector<Seen> m_seen;
};

/// Speaks Alpaca's trading-stream protocol: authenticate -> authorization, listen -> listening.
class StreamServer
{
public:
  StreamServer() : m_server(0, "127.0.0.1")
  {
    m_server.setOnClientMessageCallback(
      [this](std::shared_ptr<ix::ConnectionState>, ix::WebSocket& ws, const ix::WebSocketMessagePtr& msg) {
        if (msg->type == ix::WebSocketMessageType::Open) { ++m_connections; return; }
        if (msg->type != ix::WebSocketMessageType::Message) return;
        {
          std::lock_guard<std::mutex> l(m_mutex);
          m_received.push_back(msg->str);
        }
        if (msg->str.find("\"authenticate\"") != std::string::npos)
        {
          const bool good = msg->str.find("\"key_id\":\"" + m_valid_key + "\"") != std::string::npos;
          ws.send(std::string(R"({"stream":"authorization","data":{"action":"authenticate","status":")") +
                  (good ? "authorized" : "unauthorized") + R"("}})");
        }
        else if (msg->str.find("\"listen\"") != std::string::npos)
        {
          ws.send(R"({"stream":"listening","data":{"streams":["trade_updates"]}})");
          for (const auto& u : m_updates_on_listen) ws.send(u);   // events pushed right after listen
        }
      });
    auto [ok, err] = m_server.listen();
    if (!ok) throw std::runtime_error("fake stream server failed: " + err);
    m_server.start();
  }
  ~StreamServer() { m_server.stop(); }

  std::string url() { return "ws://127.0.0.1:" + std::to_string(m_server.getPort()); }
  int connections() const { return m_connections; }
  void drop_all_clients() { for (auto& c : m_server.getClients()) c->close(); }
  void set_valid_key(std::string k) { m_valid_key = std::move(k); }
  void push_on_listen(std::string json) { m_updates_on_listen.push_back(std::move(json)); }
  int count_received(const std::string& needle)
  {
    std::lock_guard<std::mutex> l(m_mutex);
    int n = 0;
    for (auto& m : m_received) if (m.find(needle) != std::string::npos) ++n;
    return n;
  }

private:
  ix::WebSocketServer m_server;
  std::atomic<int> m_connections{0};
  std::string m_valid_key = "key";
  std::vector<std::string> m_updates_on_listen;
  std::mutex m_mutex;
  std::vector<std::string> m_received;
};

} // namespace fake
