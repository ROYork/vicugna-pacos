/**
 * Manual integration test of order handling against Alpaca's PAPER environment.
 *
 *   paper_order_roundtrip --yes-paper [raw_stream_log.jsonl]
 *
 * Places limit orders priced far from the market (they cannot fill), exercises
 * lookup / replace / cancel / bracket legs / server-side rejection / 404 paths while
 * the trade-update stream runs, and cancels everything it created. It refuses to
 * run if the account already has open orders, and never cancels orders it did not create.
 */
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <mutex>
#include <set>
#include <thread>

#include "vp/MarketDataClient.h"
#include "vp/TradingClient.h"

using namespace std::chrono_literals;

static int g_fail = 0;
static void check(bool ok, const std::string& what)
{
  std::cout << (ok ? "  ok   " : "  FAIL ") << what << "\n";
  if (!ok) ++g_fail;
}
static void section(const char* s) { std::cout << "\n== " << s << "\n"; }

static bool wait_until(auto pred, std::chrono::seconds timeout = 10s)
{
  const auto end = std::chrono::steady_clock::now() + timeout;
  while (std::chrono::steady_clock::now() < end)
  {
    if (pred()) return true;
    std::this_thread::sleep_for(100ms);
  }
  return pred();
}

int main(int argc, char** argv)
{
  const std::string flag = argc > 1 ? argv[1] : "";
  if (flag != "--yes-paper" && flag != "--cleanup-recent")
  {
    std::cerr << "This places (and cancels) real orders on the PAPER account.\n"
                 "  --yes-paper        run the round trip\n"
                 "  --cleanup-recent   cancel open orders created in the last 15 minutes\n";
    return 2;
  }
  const char* key = std::getenv("APCA_API_KEY_ID");
  const char* secret = std::getenv("APCA_API_SECRET_KEY");
  if (!key || !secret) { std::cerr << "APCA_API_KEY_ID / APCA_API_SECRET_KEY not set\n"; return 2; }

  vp::TradingClient client(key, secret, /*paper=*/true);

  if (flag == "--cleanup-recent")
  {
    // Orders created in the last 15 minutes (string compare works: RFC-3339 UTC timestamps).
    const auto cutoff = std::chrono::system_clock::now() - 15min;
    auto t = std::chrono::system_clock::to_time_t(cutoff);
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y-%m-%dT%H:%M:%SZ", std::gmtime(&t));
    int n = 0;
    for (auto& o : client.get_orders({.status = vp::QueryOrderStatus::open}))
    {
      if (o.created_at >= buf)
      {
        std::cout << "canceling " << o.id << " " << o.symbol << " " << to_str(o.side) << " created " << o.created_at << "\n";
        client.cancel_order_by_id(o.id);
        ++n;
      }
      else std::cout << "leaving older order " << o.id << " (created " << o.created_at << ")\n";
    }
    std::cout << "canceled " << n << " order(s)\n";
    return 0;
  }

  std::ofstream raw_log;
  if (argc > 2) raw_log.open(argv[2]);
  std::vector<std::string> mine;   // order ids this run created and must clean up

  try
  {
    vp::MarketDataClient data(key, secret);
    const std::string run_id = std::to_string(std::chrono::system_clock::now().time_since_epoch().count() / 1000000);

    section("preconditions");
    auto open_before = client.get_orders({.status = vp::QueryOrderStatus::open});
    check(open_before.empty(), "no pre-existing open orders (" + std::to_string(open_before.size()) + ")");
    if (!open_before.empty()) { std::cerr << "Refusing to continue.\n"; return 3; }

    // ---- trade update stream (raw so every message can be logged and typed-parsed) ----
    std::mutex m;
    std::vector<vp::TradeUpdate> updates;
    std::vector<std::string> unparsed;
    std::atomic<bool> listening{false};
    client.start_trade_stream([&](const std::string& msg) {
      std::lock_guard<std::mutex> l(m);
      if (raw_log.is_open()) raw_log << msg << "\n";
      if (msg.find("\"listening\"") != std::string::npos) listening = true;
      if (msg.find("\"trade_updates\"") != std::string::npos && msg.find("\"event\"") != std::string::npos)
      {
        struct Env { std::string stream; vp::TradeUpdate data; };  // local only for parsing
        vp::TradeUpdate u;
        // extract the "data" object by parsing the envelope generically
        glz::generic g;
        if (glz::read_json(g, msg) || !g.is_object()) { unparsed.push_back(msg); return; }
        std::string data_json;
        (void)glz::write_json(g.get<glz::generic::object_t>().at("data"), data_json);
        if (glz::read<vp::json_read_opts>(u, data_json)) unparsed.push_back(msg);
        else updates.push_back(u);
      }
    });
    check(wait_until([&] { return listening.load(); }), "trade stream authorized and listening");

    // ---- prices ----
    section("reference prices");
    auto aapl_bar = data.get_stock_latest_bars({"AAPL"}, vp::DataFeed::iex).at("AAPL");
    const double aapl_px = aapl_bar.close();
    const double aapl_limit = std::floor(aapl_px * 0.5);
    std::cout << "  AAPL last " << aapl_px << " -> buy limit " << aapl_limit << "\n";
    auto btc_bar = data.get_crypto_latest_bars({"BTC/USD"}).at("BTC/USD");
    const double btc_limit = std::floor(btc_bar.close() * 0.5);
    std::cout << "  BTC/USD last " << btc_bar.close() << " -> buy limit " << btc_limit << "\n";

    // ---- 1. simple limit order ----
    section("submit limit order");
    const std::string cid1 = "vp-rt-" + run_id + "-1";
    auto o1 = client.submit_order(vp::OrderRequest::limit("AAPL", vp::OrderSide::buy, 1, aapl_limit,
                                                          vp::TimeInForce::day).with_client_order_id(cid1));
    mine.push_back(o1.id);
    std::cout << "  " << o1.id << " status=" << to_str(o1.status) << " class='" << to_str(o1.order_class) << "'\n";
    check(!o1.id.empty() && o1.client_order_id == cid1, "id assigned, client_order_id echoed");
    check(o1.symbol == "AAPL" && o1.side == vp::OrderSide::buy && o1.order_type == vp::OrderType::limit,
          "symbol/side/type parsed");
    check(o1.limit_price && *o1.limit_price == aapl_limit, "limit_price parsed as double");
    check(o1.qty == "1" && o1.filled_qty == "0", "qty/filled_qty strings");
    check(!o1.filled_avg_price.has_value() && !o1.filled_at.has_value(), "unfilled: filled_* empty");
    check(o1.status == vp::OrderStatus::new_ || o1.status == vp::OrderStatus::accepted ||
          o1.status == vp::OrderStatus::pending_new, "status is a live state");
    check(o1.time_in_force == vp::TimeInForce::day && !o1.extended_hours, "tif/extended_hours");
    check(!o1.created_at.empty() && !o1.submitted_at.empty(), "timestamps present");

    section("lookups");
    auto by_id = client.get_order_by_id(o1.id);
    check(by_id && by_id->id == o1.id, "get_order_by_id");
    auto by_cid = client.get_order_by_client_id(cid1);
    check(by_cid && by_cid->id == o1.id, "get_order_by_client_id");
    auto open1 = client.get_orders({.status = vp::QueryOrderStatus::open, .symbols = std::vector<std::string>{"AAPL"}});
    check(open1.size() == 1 && open1[0].id == o1.id, "get_orders(open, symbols=AAPL) finds exactly it");
    check(!client.get_order_by_id("00000000-0000-0000-0000-000000000000").has_value(), "unknown id -> nullopt");
    check(!client.get_order_by_client_id("vp-no-such-order").has_value(), "unknown client id -> nullopt");

    // ---- 2. replace ----
    section("replace order");
    vp::ReplaceOrderRequest rep;
    rep.limit_price = aapl_limit + 1;
    auto o1b = client.replace_order_by_id(o1.id, rep);
    mine.push_back(o1b.id);
    std::cout << "  new id " << o1b.id << " replaces " << o1b.replaces.value_or("?") << "\n";
    check(o1b.id != o1.id, "replacement has a new id");
    check(o1b.replaces && *o1b.replaces == o1.id, "replaces -> original id");
    check(o1b.limit_price && *o1b.limit_price == aapl_limit + 1, "limit_price updated");
    auto old = client.get_order_by_id(o1.id);
    check(wait_until([&] { old = client.get_order_by_id(o1.id); return old && old->status == vp::OrderStatus::replaced; }),
          "original order status == replaced");
    check(old && old->replaced_by && *old->replaced_by == o1b.id && old->replaced_at.has_value(),
          "original has replaced_by / replaced_at");

    // ---- 3. bracket ----
    section("bracket order (legs)");
    const std::string cid2 = "vp-rt-" + run_id + "-2";
    auto br = client.submit_order(
      vp::OrderRequest::limit("AAPL", vp::OrderSide::buy, 1, aapl_limit).with_bracket(aapl_limit * 3, aapl_limit / 2)
        .with_client_order_id(cid2));
    mine.push_back(br.id);
    check(br.order_class == vp::OrderClass::bracket, "order_class == bracket");
    check(br.group_id.has_value() && br.group_role && *br.group_role == "entry", "group_id / group_role=entry");
    auto brn = client.get_order_by_id(br.id, /*nested=*/true);
    check(brn && brn->legs && brn->legs->size() == 2, "nested lookup returns 2 legs");
    if (brn && brn->legs)
    {
      for (auto& leg : *brn->legs)
      {
        mine.push_back(leg.id);
        std::cout << "  leg " << leg.id << " type=" << to_str(leg.order_type) << " role=" << leg.group_role.value_or("?")
                  << " status=" << to_str(leg.status) << "\n";
        check(leg.group_id == br.group_id, "leg shares group_id");
        check(leg.side == vp::OrderSide::sell, "leg side == sell");
      }
    }

    // ---- 4. crypto ----
    section("crypto limit order");
    std::optional<vp::Order> cr;
    try
    {
      cr = client.submit_order(
        vp::OrderRequest::limit("BTC/USD", vp::OrderSide::buy, 0.001, btc_limit, vp::TimeInForce::gtc));
      mine.push_back(cr->id);
      check(cr->asset_class == vp::AssetClass::crypto && cr->symbol == "BTC/USD", "asset_class crypto, symbol BTC/USD");
      check(cr->qty == "0.001", "fractional qty preserved: " + cr->qty);
      check(cr->time_in_force == vp::TimeInForce::gtc, "tif gtc");
    }
    catch (const vp::ApiError& e)
    {
      // Crypto cannot be bought on margin: an account without USD cash is rejected. That is an
      // account state, not a client bug; it still exercises ApiError parsing.
      std::cout << "  HTTP " << e.status() << " code " << e.code() << ": " << e.api_message() << "\n";
      check(e.status() == 403 && e.api_message().find("insufficient balance") != std::string::npos,
            "crypto buy rejected for lack of USD cash (account has negative cash); error parsed");
    }

    // ---- 5. server-side rejection ----
    section("server-side rejection");
    try
    {
      auto accepted = client.submit_order(vp::OrderRequest::limit("AAPL", vp::OrderSide::buy, 1000000, aapl_limit));
      mine.push_back(accepted.id);   // unexpected: make sure cleanup still covers it
      check(false, "oversized order should have been rejected");
    }
    catch (const vp::ApiError& e)
    {
      std::cout << "  HTTP " << e.status() << " code " << e.code() << ": " << e.api_message() << "\n";
      check(e.status() == 403 || e.status() == 422, "rejected with 403/422");
      check(e.code() != 0 && !e.api_message().empty(), "Alpaca error code + message parsed");
    }
    {
      // Compare by content, not by count: other orders change state asynchronously.
      bool created = false;
      for (auto& o : client.get_orders({.status = vp::QueryOrderStatus::all, .limit = 50}))
        if (o.qty == "1000000") created = true;
      check(!created, "rejection created no order (no order with qty 1000000)");
    }

    // ---- 6. 404 paths ----
    section("not-found paths");
    try { client.cancel_order_by_id("00000000-0000-0000-0000-000000000000"); check(false, "cancel unknown -> 404"); }
    catch (const vp::ApiError& e) { check(e.is_not_found(), "cancel unknown id -> ApiError 404"); }
    try { client.close_position("NOSUCHPOS"); check(false, "close unknown -> error"); }
    catch (const vp::ApiError& e) { check(e.status() == 404 || e.status() == 422, "close_position(no position) -> " + std::to_string(e.status())); }
    check(!client.get_open_position("NOSUCHPOS").has_value(), "get_open_position(unknown) -> nullopt");

    // ---- 7. cancel ----
    section("cancel");
    client.cancel_order_by_id(o1b.id);   // single cancel of the replacement order
    auto o1c = client.get_order_by_id(o1b.id);
    check(wait_until([&] { o1c = client.get_order_by_id(o1b.id); return o1c && o1c->status == vp::OrderStatus::canceled; }),
          "cancel_order_by_id -> status canceled");
    check(o1c && o1c->canceled_at.has_value(), "canceled_at set");

    auto still_open = client.get_orders({.status = vp::QueryOrderStatus::open});
    std::set<std::string> mine_set(mine.begin(), mine.end());
    bool all_mine = !still_open.empty();
    for (auto& o : still_open) if (!mine_set.count(o.id)) all_mine = false;
    check(all_mine, "every remaining open order was created by this run (" + std::to_string(still_open.size()) + ")");
    if (all_mine)
    {
      auto results = client.cancel_orders();
      std::cout << "  cancel_orders -> " << results.size() << " entries\n";
      check(!results.empty(), "cancel_orders returned per-order entries");
      for (auto& r : results)
      {
        std::string body_json = "(none)";
        if (r.body) (void)glz::write_json(*r.body, body_json);
        std::cout << "    " << r.id << " status " << r.status << " body " << body_json.substr(0, 120) << "\n";
        check(r.status == 200, "entry status 200");
      }
    }
    check(wait_until([&] { return client.get_orders({.status = vp::QueryOrderStatus::open}).empty(); }),
          "no open orders remain");

    // ---- stream results ----
    section("trade-update stream");
    std::this_thread::sleep_for(2s);
    {
      std::lock_guard<std::mutex> l(m);
      for (auto& u : updates)
        std::cout << "  " << u.event << " " << u.order.symbol << " " << u.order.id.substr(0, 8)
                  << " status=" << to_str(u.order.status) << (u.price ? " price=" + std::to_string(*u.price) : "") << "\n";
      auto seen = [&](const char* ev) {
        for (auto& u : updates) if (u.event == ev) return true;
        return false;
      };
      check(seen("new"), "received 'new' events");
      check(seen("canceled"), "received 'canceled' events");
      check(seen("replaced"), "received 'replaced' event");
      check(unparsed.empty(), "every trade update parsed (" + std::to_string(unparsed.size()) + " failures)");
      for (auto& u : updates) if (!u.event_type()) { check(false, "unknown event type: " + u.event); }
    }
    client.stop_trade_stream();
  }
  catch (const std::exception& e)
  {
    std::cerr << "\nEXCEPTION: " << e.what() << "\n";
    ++g_fail;
    std::cerr << "cleaning up " << mine.size() << " order(s) created by this run...\n";
    for (const auto& id : mine)
    {
      try { client.cancel_order_by_id(id); } catch (const std::exception&) { /* already final or a held leg */ }
    }
  }
  std::cout << "\n" << (g_fail ? "FAILED" : "ALL CHECKS PASSED") << " (" << g_fail << " failure(s))\n";
  return g_fail ? 1 : 0;
}
