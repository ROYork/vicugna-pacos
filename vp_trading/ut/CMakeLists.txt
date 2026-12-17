add_executable(ut_vp_trading
    ut_TradingClient.cpp
    ut_TradingStream.cpp
)

# vp_trading first: its fetched IXWebSocket headers must precede any system
# include dir (e.g. /opt/homebrew/include from GTest) that holds an older copy.
target_link_libraries(ut_vp_trading
    vp_trading
    GTest::gtest_main
    GTest::gtest
)

include(GoogleTest)
gtest_discover_tests(ut_vp_trading)
