# vicugna-pacos (ALPACA)

This is a C++ representation of the official Python API to the ALPACA trading system.

The version of the Python API we currently reference automatically fetched by cmake and
is located at `build/_deps/alpaca_py-src` for reference.

## Python Clients

### Trading

| Python Object | Python Ref                 | C++ Imp         | Status         |
| ------------- | -------------------------- | --------------- | -------------- |
| TradingClient | alpaca/trading/client.py   | TradingClient.h | WIP            |
| TradingStream | alpaca/trading/stream.py   |                 |                |
|               |                            |                 |                |

### Data

| Python Object            | Python Ref                          | C++ Imp                | Status                                   |
| ------------------------ | ----------------------------------- | ---------------------- | ---------------------------------------- |
| StockHistoricalDataClient| alpaca/data/historical/stock.py     | MarketDataClient.h     | bars (paged), latest bars/trades/quotes, snapshots |
| CryptoHistoricalDataClient| alpaca/data/historical/crypto.py   | MarketDataClient.h     | bars (paged), latest bars                |
| StockDataStream          | alpaca/data/live/stock.py           | MarketDataStream.h     | trades/quotes/bars, auto-reconnect       |

Networking for the data libraries uses Glaze's HTTP/WebSocket clients (ASIO + OpenSSL).

