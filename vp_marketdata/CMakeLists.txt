# vp_marketdata — Alpaca market data REST client and real-time stream (Glaze + ASIO)
add_library(vp_marketdata
    src/MarketDataClient.cpp
    src/MarketDataStream.cpp
)

target_sources(vp_marketdata PUBLIC
    FILE_SET HEADERS
    BASE_DIRS ${CMAKE_CURRENT_LIST_DIR}/include
    FILES
    include/vp/MarketDataClient.h
    include/vp/MarketDataStream.h
)

target_link_libraries(vp_marketdata PUBLIC
    vp_api
    glaze::asio
    ixwebsocket
)

target_include_directories(vp_marketdata PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

add_subdirectory(ut)
