cmake_minimum_required(VERSION 3.16)

project(MediaNotification VERSION 0.1 LANGUAGES CXX)

# 此项目仅支持 Windows
if(NOT WIN32)
    message(FATAL_ERROR "MediaNotification is Windows-only. Current platform: ${CMAKE_SYSTEM_NAME}")
endif()

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 REQUIRED Core COMPONENTS Widgets LinguistTools Concurrent)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets LinguistTools Concurrent)
find_package(WindowsVisualEffect 7.9 REQUIRED)

set(TS_FILES
    i18n/MediaNotification_zh_CN.ts
    i18n/MediaNotification_en_US.ts
)

set(PROJECT_SOURCES
    main.cpp
    notifywindow.h notifywindow.cpp notifywindow.ui
    mediasession.h mediasession.cpp mediasession_private.h
    resources.qrc appicon.rc
    ${TS_FILES}
    # app.manifest
)

qt6_add_executable(MediaNotification
    WIN32  # Windows GUI 应用，不显示控制台窗口
    MANUAL_FINALIZATION
    ${PROJECT_SOURCES}
)

# qt6_create_translation(
#     QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES}
#     LUPDATE_OPTIONS -idbased
# )

qt6_add_translations(MediaNotification
    TS_FILES ${TS_FILES}
)

target_link_libraries(MediaNotification PRIVATE Qt6::Core Qt6::Widgets Qt::Concurrent)
target_link_libraries(MediaNotification PRIVATE WindowsVisualEffect) # custom interface

# Windows Runtime (WinRT) 支持
# 添加Windows Runtime支持
target_compile_options(MediaNotification PRIVATE
    "/permissive-"      # 严格的C++标准遵从
    "/Zc:twoPhase"      # 两阶段名称查找
    "/bigobj"           # 支持更多代码
    "/std:c++latest"    # 使用最新C++标准以支持WinRT
)

# 链接必要的Windows Runtime库
target_link_libraries(MediaNotification PRIVATE
    WindowsApp.lib      # Windows应用支持
    runtimeobject.lib   # Windows Runtime对象支持
)

# 设置Windows特性宏
target_compile_definitions(MediaNotification PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    UNICODE
    _UNICODE
    _WIN32_WINNT=0x0A00     # Windows 10
    WINVER=0x0A00
    NTDDI_VERSION=0x0A000000  # Windows 10
)

# MSVC特定选项
if(MSVC)
    target_compile_options(MediaNotification PRIVATE
        /EHsc           # C++异常处理
        /Zc:wchar_t     # wchar_t是内置类型
        /Zc:inline      # 移除未引用函数
    )
endif()

include(GNUInstallDirs)
install(TARGETS MediaNotification
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(MediaNotification)
endif()
