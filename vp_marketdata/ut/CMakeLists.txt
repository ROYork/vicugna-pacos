add_executable(ut_vp_marketdata
    ut_MarketDataClient.cpp
    ut_MarketDataStream.cpp
)

# vp_marketdata first: its fetched IXWebSocket headers must precede any system
# include dir (e.g. /opt/homebrew/include from GTest) that holds an older copy.
target_link_libraries(ut_vp_marketdata
    vp_marketdata
    GTest::gtest_main
    GTest::gtest
)

include(GoogleTest)
gtest_discover_tests(ut_vp_marketdata)
