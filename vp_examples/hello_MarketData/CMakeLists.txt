# hello_MarketData example: historical bars, snapshots and a short live stream
add_executable(hello_MarketData
    main.cpp
)

target_link_libraries(hello_MarketData PRIVATE
    vp_marketdata
)
