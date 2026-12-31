cmake_minimum_required(VERSION 3.16)
project(mediafinder LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network Multimedia MultimediaWidgets)
# libsodium does the encryption (Argon2id + XChaCha20-Poly1305).
find_package(PkgConfig REQUIRED)
pkg_check_modules(SODIUM REQUIRED IMPORTED_TARGET libsodium)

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
    mediatab.h
    mediastream.cpp
    mediastream.h
    devmenu.cpp
    devmenu.h
    mediafinder.cpp
    mediafinder.h
)

set(LIBS
    Qt6::Widgets
    Qt6::Network
    Qt6::Multimedia
    Qt6::MultimediaWidgets
    PkgConfig::SODIUM
)

# Media-key integration over D-Bus is Linux only.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(Qt6 REQUIRED COMPONENTS DBus)
    list(APPEND SOURCES mpris.h mpris.cpp)
    list(APPEND LIBS Qt6::DBus)
endif()

qt_add_executable(mediafinder ${SOURCES})
set_target_properties(mediafinder PROPERTIES WIN32_EXECUTABLE ON)   # no console window
target_include_directories(mediafinder PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mediafinder PRIVATE ${LIBS})
