cmake_minimum_required(VERSION 3.16)

project(MediaNotification VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets LinguistTools)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets LinguistTools)

set(TS_FILES MediaNotification_zh_CN.ts)

set(PROJECT_SOURCES
    main.cpp
    notifywindow.h notifywindow.cpp notifywindow.ui
    mediasession.h mediasession.cpp
    ${TS_FILES}
    # app.manifest
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    find_package(Qt6 REQUIRED COMPONENTS Core)

    qt_add_executable(MediaNotification
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
    )
# Define target properties for Android with Qt 6 as:
#    set_property(TARGET MediaNotification APPEND PROPERTY QT_ANDROID_PACKAGE_SOURCE_DIR
#                 ${CMAKE_CURRENT_SOURCE_DIR}/android)
# For more information, see https://doc.qt.io/qt-6/qt-add-executable.html#target-creation

    qt_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})
else()
    if(ANDROID)
        add_library(MediaNotification SHARED
            ${PROJECT_SOURCES}
        )
# Define properties for Android with Qt 5 after find_package() calls as:
#    set(ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
    else()
        add_executable(MediaNotification
            ${PROJECT_SOURCES}
        )
    endif()

    qt5_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})
endif()

target_link_libraries(MediaNotification PRIVATE Qt${QT_VERSION_MAJOR}::Widgets)
target_link_libraries(MediaNotification PRIVATE Qt6::Core)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
if(${QT_VERSION} VERSION_LESS 6.1.0)
  set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.example.MediaNotification)
endif()
set_target_properties(MediaNotification PROPERTIES
    ${BUNDLE_ID_OPTION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

# 1. 添加Windows SDK头文件路径（放在target_link_libraries之前）
if(WIN32)
    # 获取Windows SDK路径
    get_filename_component(WINDOWS_SDK_DIR "$ENV{WindowsSdkDir}" ABSOLUTE)

    # 添加Windows Runtime支持
    target_compile_options(${PROJECT_NAME} PRIVATE
        "/permissive-"  # 严格的C++标准遵从
        "/Zc:twoPhase"  # 两阶段名称查找
        "/bigobj"       # 支持更多代码
    )

    # 关键：链接必要的Windows Runtime库
    target_link_libraries(${PROJECT_NAME} PRIVATE
        WindowsApp.lib      # Windows应用支持
        runtimeobject.lib   # Windows Runtime对象支持
    )

    # 设置Windows特性宏
    target_compile_definitions(${PROJECT_NAME} PRIVATE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
        UNICODE
        _UNICODE
        _WIN32_WINNT=0x0A00     # Windows 10
        WINVER=0x0A00
        NTDDI_VERSION=0x0A000000  # Windows 10
    )

    # 如果使用MSVC编译器
    if(MSVC)
        target_compile_options(${PROJECT_NAME} PRIVATE
            /EHsc           # C++异常处理
            /Zc:wchar_t     # wchar_t是内置类型
            /Zc:inline      # 移除未引用函数
        )
    endif()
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
