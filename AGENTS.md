# AGENTS.md

Guidance for AI coding agents (Claude Code, Codex, Gemini CLI, Cursor, Copilot, etc.) working in this repository. Human contributors may find it useful too.

## Working agreements

- Do not commit or push unless the maintainer asks; they review and commit changes themselves.
- Never run anything that places orders (`paper_order_roundtrip`, or your own code calling `submit_order`) without the maintainer's explicit go-ahead, and then only against the **paper** account. Cancel only orders you created.
- Keep tool-specific files (`CLAUDE.md`, `GEMINI.md`, etc.) as thin pointers to this file, not copies.

## What this is

A C++23 port of the official Python `alpaca-py` SDK (Alpaca trading and market data). The pinned Python version is fetched by CMake into `build/_deps/alpaca_py-src` purely as a reference (not built). When adding or changing a model, enum or endpoint, compare it with the matching file there (`alpaca/trading/{client,models,requests,enums}.py`, `alpaca/data/...`).

## Build and test

```bash
cmake -S . -B build && cmake --build build -j8
cd build && ctest                                   # all tests
./vp_api/ut/ut_vp_api --gtest_filter='Calendar*'    # a single suite/test (gtest binary)
./vp_trading/ut/ut_vp_trading
./vp_marketdata/ut/ut_vp_marketdata
```

- Requires CMake >= 3.31 (Glaze v9 needs it) and OpenSSL. Dependencies (date, Glaze, IXWebSocket, GoogleTest, standalone Asio) are fetched with FetchContent at pinned tags. `find_package(date/GTest)` is tried first.
- Tests need no credentials or network: `vp_trading/ut/FakeAlpaca.h` and the stream tests in `vp_marketdata/ut` run local fake Alpaca REST/WebSocket servers.
- No lint or format target exists; match the surrounding code style. The project builds clean (no warnings) and the full test suite (~274 tests) should pass before you finish.
- Examples read `APCA_API_KEY_ID` / `APCA_API_SECRET_KEY` from the environment. `hello_TradingClient` and `hello_MarketData` are read-only. `paper_order_roundtrip --yes-paper` places and cancels real orders on the **paper** account (limit orders far from market); `--cleanup-recent` cancels open orders created in the last 15 minutes. Never point examples at the live API.

## Architecture

Four CMake targets, layered:

- **`vp_api`** (header-only, `vp_api/include/vp/`): every wire type. Enums, models (`Account`, `Order`, `Position`, `Asset`, `TradeUpdate`, ...), request builders (`OrderRequests.h`, `TradingRequests.h`) and small utilities (`url.h`, `flex_num.h`, `json_opts.h`, `AlpacaTime.h`). No networking.
- **`vp_trading`**: `TradingClient` (synchronous REST via `ix::HttpClient`, plus the `/stream` trade-update WebSocket via `ix::WebSocket`).
- **`vp_marketdata`**: `MarketDataClient` (REST via Glaze's `glz::http_client`, paged bars, latest, snapshots; stocks v2, crypto v1beta3) and `MarketDataStream` (real-time data over `ix::WebSocket`).
- **`vp_examples`**: runnable programs.

Two HTTP stacks coexist on purpose: IXWebSocket for the trading client and both WebSockets (it has automatic reconnect and a ping heartbeat that detects dead connections; Glaze's WebSocket client has neither), Glaze `http_client` for market-data REST.

### JSON conventions (the important part)

All parsing is Glaze reflection. Rules that are easy to break:

- **Parse responses with `glz::read<vp::json_read_opts>`** (ignores unknown keys). Glaze's default rejects unknown keys, and Alpaca adds fields over time.
- **Alpaca sends numbers as JSON strings** (`"123.45"`) but not consistently. Model numeric fields as plain `double`/`int` and map them in `glz::meta` with `vp::flex<&T::field>`, which accepts quoted, bare and `null`. Bars/quotes/trades from the market-data v2 API use bare numbers and need no wrapper.
- **Enums**: use `glz::enumerate("wire", value, ...)` in pairs (a C++ name like `new_`, `long_`, `short_` is NOT the wire string unless mapped). Values with an empty-string wire value (`OrderClass::empty`, `AssetExchange::EMPTY`) cannot use `enumerate`; they use the `VP_ENUM_JSON_TABLE` macro in `enum_json.h`. Enum helper functions (`to_str`, `to_json`, `X_from_str`) live in the **global** namespace, not `vp`, so unqualified calls work from anywhere.
- **Types reflected by Glaze must have external linkage**: do not put request/response structs in an anonymous namespace or declare them inside functions (use a named namespace such as `trading_detail`).
- Order JSON key mapping: `Order::order_type` is read from `"type"`; `Asset::asset_class` from `"class"`.
- Unknown-but-new enum values from Alpaca make the whole parse fail; when Alpaca adds one, add it to the enum and `ut_EnumSync.cpp`.

### TradingClient behavior to preserve

- Failures throw `vp::ApiError` (HTTP status, Alpaca `code`, `message`); status 0 means transport failure.
- Retries: GET retries on 429/502/503/504 and transport errors; POST/PATCH/DELETE retry **only on 429**. Never retry a mutating request on 5xx or timeout (could duplicate an order).
- `submit_order(OrderRequest)` calls `validate()` client-side before sending; keep new order rules there.
- IXWebSocket HTTP defaults are dangerous (30 min transfer timeout, follows redirects); the client sets 10s/30s and disables redirects.
- `Calendar::opens()/closes()` convert exchange-local Eastern times using `new_york_offset()` (hand-rolled US DST rule); do not append `Z`.
- Trade/data streams reconnect automatically and re-authenticate on every `Open`; events can be missed while disconnected, so callers reconcile with `get_orders()`.

## Gotchas

- **Include order matters on macOS.** If Homebrew has an older `ixwebsocket` (or GTest) in `/opt/homebrew/include`, it can shadow the fetched headers and cause ABI/link errors. Root `CMakeLists.txt` forces standalone Asio (`CMAKE_DISABLE_FIND_PACKAGE_Boost`) so Boost never adds that path, and test targets list their own library before `GTest::` in `target_link_libraries`. Keep both.
- `std::chrono::parse` is not available in Apple's libc++, so timestamp parsing depends on Howard Hinnant's `date` library (`AlpacaTime.h`).
- `glaze_INSTALL` and `glaze_ENABLE_SSL` are forced ON in the root `CMakeLists.txt` (needed for the `vp_api` export set and for HTTPS/WSS). `.gitignore` excludes `build/`.
- Not implemented yet: watchlists, option contracts/exercise, news / corporate actions / options / screener data endpoints.
