add_executable(odin_tests
    TestDownloadEngineProtocol.cpp
    TestHelpers.h
    TestLz4AndGunzip.cpp
    TestMD5.cpp
    TestManifestVerifier.cpp
    TestPitAndTar.cpp
)

if(MSVC)
    target_compile_options(odin_tests PRIVATE /W4 /permissive-)
endif()

target_link_libraries(odin_tests PRIVATE
    odin_core
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(odin_tests)
