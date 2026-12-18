enable_testing()

include(GoogleTest)

add_executable(gameTest
    waterMapTest.cpp
    waterSurveyTest.cpp
    splitOnGridTest.cpp
    waterfallsTest.cpp
    terrainHeightTest.cpp
    terrainDetailTest.cpp
    )

target_link_libraries(gameTest
    ${LINK_UNIX_LIBRARIES}
    game
    gtest_main)

gtest_discover_tests(gameTest
    TEST_SUFFIX .gameTest
)
