# vicugna-pacos (ALPACA)

This is a C++ representation of the official Python API to the ALPACA trading system.

The version of the Python API we currently reference automatically fetched by cmake and
is located at `build/_deps/alpaca_py-src` for reference.

## Python Clients

### Trading

| Python Object | Python Ref                 | C++ Imp         | Status         |
| ------------- | -------------------------- | --------------- | -------------- |
| TradingClient | alpaca/trading/client.py   | TradingClient.h | account, configurations, portfolio history, assets, calendar, clock, orders (all order classes, replace, cancel), positions (close / close all) |
| TradingStream | alpaca/trading/stream.py   | TradingClient.h (`start_trade_updates`) | typed trade updates, auto-reconnect, heartbeat |
| Watchlists, option contracts / exercise | alpaca/trading/client.py | | not yet implemented |

### Data

| Python Object            | Python Ref                          | C++ Imp                | Status                                   |
| ------------------------ | ----------------------------------- | ---------------------- | ---------------------------------------- |
| StockHistoricalDataClient| alpaca/data/historical/stock.py     | MarketDataClient.h     | bars (paged), latest bars/trades/quotes, snapshots |
| CryptoHistoricalDataClient| alpaca/data/historical/crypto.py   | MarketDataClient.h     | bars (paged), latest bars                |
| StockDataStream          | alpaca/data/live/stock.py           | MarketDataStream.h     | trades/quotes/bars, auto-reconnect       |

Networking for the data libraries uses Glaze's HTTP/WebSocket clients (ASIO + OpenSSL).

