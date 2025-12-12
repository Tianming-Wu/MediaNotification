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
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    find_package(Qt6 REQUIRED COMPONENTS Core)

    qt_add_executable(MediaNotification
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
        app.manifest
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

# 处理平台相关内容
if(WIN32)
    # 添加Windows媒体控制相关的库
    set(WINDOWS_SDK_VERSION "10.0.26100.0") # 根据你的SDK版本调整
    target_compile_definitions(MediaNotification PRIVATE
        _WIN32_WINNT=0x0A00  # Windows 10
        WINVER=0x0A00
        NTDDI_VERSION=0x0A000006  # Windows 10 1803
    )

    # 链接必要的库
    target_link_libraries(MediaNotification PRIVATE
        windowsapp runtimeobject
    )

    # 在CMake中嵌入清单
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/app.manifest")
        set_target_properties(MediaNotification PROPERTIES
            LINK_FLAGS "/MANIFEST:EMBED /MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/app.manifest"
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
