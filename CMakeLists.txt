cmake_minimum_required(VERSION 3.16)
project(mediafinder LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

if(ANDROID)
    find_package(Qt6 REQUIRED COMPONENTS Widgets Network Multimedia MultimediaWidgets)
else()
    find_package(Qt6 REQUIRED COMPONENTS Widgets Network Multimedia MultimediaWidgets DBus)
    # libsodium does the encryption (Argon2id + XChaCha20-Poly1305).
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SODIUM REQUIRED IMPORTED_TARGET libsodium)
endif()

set(SOURCES
    main.cpp
    config.cpp
    config.h
    setupdialog.cpp
    setupdialog.h
    util.cpp
    util.h
    style.h
    widgets.h
    blacklist.cpp
    blacklist.h
    passworddialog.cpp
    passworddialog.h
    mediaviewer.cpp
    mediaviewer.h
    mediastream.cpp
    mediastream.h
    devmenu.cpp
    devmenu.h
    mediafinder.cpp
    mediafinder.h
)

if(NOT ANDROID)
    list(APPEND SOURCES mpris.h mpris.cpp)
endif()

qt_add_executable(mediafinder ${SOURCES})

if(ANDROID)
    qt_finalize_executable(mediafinder)
endif()

target_include_directories(mediafinder PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

set(LIBS
    Qt6::Widgets
    Qt6::Network
    Qt6::Multimedia
    Qt6::MultimediaWidgets
)

if(NOT ANDROID)
    list(APPEND LIBS Qt6::DBus PkgConfig::SODIUM)
endif()

target_link_libraries(mediafinder PRIVATE ${LIBS})
