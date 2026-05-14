cmake_minimum_required(VERSION 3.21)

project(ClassLANStudent VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

option(ENABLE_DEBUG_LOG "Enable debug logging to file" OFF)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Network)

qt_standard_project_setup()

set(STUDENT_SOURCES
    src/main.cpp
    inc/main.h
    src/widget/main_window/main_window.cpp
    inc/widget/main_window/main_window.h
    src/widget/main_window/main_window.ui
    src/widget/settings/settings_widget.cpp
    inc/widget/settings/settings_widget.h
    src/widget/settings/settings_widget.ui
    src/widget/settings/certificate_manager.cpp
    inc/widget/settings/certificate_manager.h
    src/widget/settings/certificate_manager.ui
    src/widget/connect/connect_widget.cpp
    inc/widget/connect/connect_widget.h
    src/widget/connect/connect_widget.ui
    src/widget/connect/sign_in_widget.cpp
    inc/widget/connect/sign_in_widget.h
    src/widget/connect/sign_in_widget.ui
    src/client/class_client.cpp
    inc/client/class_client.h
    src/widget/chat/chat_widget.cpp
    src/widget/chat/chat_widget.h
    src/widget/chat/chat_widget.ui
    inc/widget/about/about_widget.h
    src/widget/about/about_widget.cpp
    src/widget/about/about_widget.ui
    src/widget/update/update_widget.cpp
    inc/widget/update/update_widget.h
    src/widget/update/update_widget.ui
    src/vnc/vnc_viewer_widget.cpp
    inc/vnc/vnc_viewer_widget.h
    src/vnc/broadcast_receiver.cpp
    inc/vnc/broadcast_receiver.h
    src/resource/student.qrc
)

qt_add_executable(ClassLANStudent WIN32 ${STUDENT_SOURCES})

set_target_properties(ClassLANStudent PROPERTIES
    WIN32_EXECUTABLE TRUE
    ICON "src/resource/icon/app.ico"
)

# OpenSSL support: prefer project-local prebuilt tree under Lib/openssl-prebuilt
if(NOT DEFINED OPENSSL_ROOT_DIR)
    if(EXISTS "${CMAKE_SOURCE_DIR}/Lib/openssl-prebuilt")
        message(STATUS "Using prebuilt OpenSSL at ${CMAKE_SOURCE_DIR}/Lib/openssl-prebuilt")
        set(OPENSSL_ROOT_DIR "${CMAKE_SOURCE_DIR}/Lib/openssl-prebuilt" CACHE PATH "OpenSSL root" FORCE)
    endif()
endif()

find_package(OpenSSL REQUIRED)

# libvncserver support - use prebuilt library
set(LIBVNCSERVER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../Lib/libvncserver-prebuilt/mingw-w64-x86_64-libvncserver-0.9.15-3-any/mingw64")
set(LIBVNCSERVER_INCLUDE_DIR "${LIBVNCSERVER_DIR}/include")
set(LIBVNCSERVER_LIB_DIR "${LIBVNCSERVER_DIR}/lib")

# Add libvncserver include directory
include_directories(${LIBVNCSERVER_INCLUDE_DIR})

# Link against prebuilt libraries
link_directories(${LIBVNCSERVER_LIB_DIR})

target_sources(ClassLANStudent PRIVATE
        src/crypto/openssl_cert.cpp
)

target_include_directories(ClassLANStudent PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/inc
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/widget/main_window
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/widget/settings
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/widget/connect
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/client
    ${CMAKE_CURRENT_SOURCE_DIR}/src/widget/about
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/widget/about
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/widget/update
    ${CMAKE_CURRENT_SOURCE_DIR}/src/vnc
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/vnc
)

target_link_libraries(ClassLANStudent PRIVATE
    Qt6::Core
    Qt6::Widgets
    Qt6::Network
    OpenSSL::Crypto
    OpenSSL::SSL
    "${LIBVNCSERVER_LIB_DIR}/libvncclient.dll.a"
)

if(ENABLE_DEBUG_LOG)
    target_compile_definitions(ClassLANStudent PRIVATE ENABLE_DEBUG_LOG)
endif()

install(TARGETS ClassLANStudent RUNTIME DESTINATION .)
