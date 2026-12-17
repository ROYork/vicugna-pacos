# paper_order_roundtrip: manual integration test against the PAPER trading API
add_executable(paper_order_roundtrip main.cpp)
target_link_libraries(paper_order_roundtrip PRIVATE vp_marketdata vp_trading)
