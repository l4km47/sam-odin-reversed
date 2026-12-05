add_library(odin_core STATIC
    Constants.cpp
    Constants.h
    DownloadEngine.cpp
    DownloadEngine.h
    GunzipEngine.cpp
    GunzipEngine.h
    IOdinObserver.h
    ISerialTransport.h
    Lz4Frame.cpp
    Lz4Frame.h
    MD5.cpp
    MD5.h
    ManifestVerifier.cpp
    ManifestVerifier.h
    Structures.h
    WinSerialTransport.cpp
    WinSerialTransport.h
)

target_include_directories(odin_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_definitions(odin_core PUBLIC
    UNICODE
    _UNICODE
    WINVER=0x0A00
    _WIN32_WINNT=0x0A00
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS
)

if(MSVC)
    target_compile_options(odin_core PRIVATE /W4 /permissive-)
endif()

target_link_libraries(odin_core PUBLIC
    ZLIB::ZLIB
    lz4::lz4
    cryptopp::cryptopp
)
