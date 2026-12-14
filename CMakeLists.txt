cmake_minimum_required(VERSION 3.16)
project(emoji-keyboard-dtk VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

include(GNUInstallDirs)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Svg Network LinguistTools)
find_package(Dtk6 REQUIRED COMPONENTS Core Gui Widget)
find_package(X11 REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(XKBCOMMON REQUIRED IMPORTED_TARGET xkbcommon)

if(NOT X11_Xtst_FOUND)
    message(FATAL_ERROR "libXtst (XTest + XRecord) is required")
endif()

set(APP_DATA_DIR "${CMAKE_INSTALL_FULL_DATADIR}/${PROJECT_NAME}")

qt_add_executable(${PROJECT_NAME}
    src/main.cpp
    src/application.h       src/application.cpp
    src/emojidata.h         src/emojidata.cpp
    src/settings.h          src/settings.cpp
    src/recentstore.h       src/recentstore.cpp
    src/emojiview.h         src/emojiview.cpp
    src/mainwindow.h        src/mainwindow.cpp
    src/settingspage.h      src/settingspage.cpp
    src/textexpander.h      src/textexpander.cpp
    src/x11/globalhotkey.h  src/x11/globalhotkey.cpp
    src/x11/keyboardmonitor.h src/x11/keyboardmonitor.cpp
    src/x11/output.h        src/x11/output.cpp
)

file(GLOB CATEGORY_ICONS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} assets/categories/*.svg)
file(GLOB APP_ICONS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} assets/icons/*)
qt_add_resources(${PROJECT_NAME} "assets"
    PREFIX "/"
    BASE assets
    FILES
        assets/data/emoji.json
        assets/data/categories.json
        ${CATEGORY_ICONS}
        ${APP_ICONS}
)

qt_add_translations(${PROJECT_NAME}
    TS_FILES translations/${PROJECT_NAME}_es.ts
    RESOURCE_PREFIX "/i18n"
    LUPDATE_OPTIONS -no-obsolete
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    APP_VERSION="${PROJECT_VERSION}"
    APP_DATA_DIR="${APP_DATA_DIR}"
    APP_SOURCE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
    QT_NO_KEYWORDS
)

target_include_directories(${PROJECT_NAME} PRIVATE src)

target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Svg Qt6::Network
    Dtk6::Core Dtk6::Gui Dtk6::Widget
    X11::X11 X11::Xtst X11::xcb
    PkgConfig::XKBCOMMON
)

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY assets/emoji DESTINATION ${CMAKE_INSTALL_DATADIR}/${PROJECT_NAME})
install(FILES misc/${PROJECT_NAME}.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES assets/icons/icon.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
        RENAME ${PROJECT_NAME}.svg)
