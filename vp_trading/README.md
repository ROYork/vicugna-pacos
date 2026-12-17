# Trading Interface

A C++ representation of the Python Trading utilities: ```<python_src>/alpaca/trading```

```cpp
vp::TradingClient client(key, secret);            // paper; pass `false` for live

// Orders are built, validated client-side, then submitted.
auto order = client.submit_order(
  vp::OrderRequest::limit("AAPL", vp::OrderSide::buy, 10, 150.25).with_bracket(160.0, 145.0));

client.replace_order_by_id(order.id, {.limit_price = 151.0});
client.cancel_order_by_id(order.id);
client.close_position("AAPL", {.percentage = 50});

// Order lifecycle events, with automatic reconnect + re-authentication.
client.start_trade_updates(
  [](const vp::TradeUpdate& u) { /* u.event, u.order, u.price, u.qty */ },
  [](const std::string& status) { /* "connected", "authorized", "listening", "disconnected", ... */ });
```

* Failures throw `vp::ApiError` (HTTP status, Alpaca error code and message).
* GETs retry on 429/5xx and transport errors; mutating calls retry only on 429, so an order is never sent twice.
* After a stream reconnect, events may have been missed: reconcile with `get_orders()`.
* `ut/` tests run against local fake Alpaca REST and stream servers (`ut/FakeAlpaca.h`); no credentials needed.
