set(CMAKE_MFC_FLAG 1)

add_executable(Odin3 WIN32
    DeviceManager.cpp
    DeviceManager.h
    GunzipDlg.cpp
    GunzipDlg.h
    Odin3.rc
    Odin3App.cpp
    Odin3App.h
    Odin3Dlg.cpp
    Odin3Dlg.h
    Resource.h
    Win32Messages.h
    Win32UiObserver.cpp
    Win32UiObserver.h
)

target_include_directories(Odin3 PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_definitions(Odin3 PRIVATE
    UNICODE
    _UNICODE
    WINVER=0x0A00
    _WIN32_WINNT=0x0A00
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS
)

if(MSVC)
    target_compile_options(Odin3 PRIVATE /W4 /permissive-)
    target_link_options(Odin3 PRIVATE /MANIFEST:NO)
endif()

target_link_libraries(Odin3 PRIVATE
    odin_core
    comctl32
    shell32
    advapi32
)

add_custom_command(TARGET Odin3 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/Odin3.ini"
        "$<TARGET_FILE_DIR:Odin3>/Odin3.ini"
    COMMENT "Copying Odin3.ini next to Odin3.exe"
)
