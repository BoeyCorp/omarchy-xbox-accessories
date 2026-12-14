cmake_minimum_required(VERSION 3.21)
project(omarchy-xbox-accessories VERSION 0.1.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 DBus Svg Test)
# The daemon finds and watches the controller with udev.
find_package(PkgConfig REQUIRED)
pkg_check_modules(UDEV REQUIRED IMPORTED_TARGET libudev)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB omarchy_xbox_accessories_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM omarchy_xbox_accessories_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(omarchy-xbox-accessories_core STATIC ${omarchy_xbox_accessories_sources})
target_include_directories(omarchy-xbox-accessories_core PUBLIC src)
target_link_libraries(omarchy-xbox-accessories_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus Qt6::Svg PkgConfig::UDEV)
target_compile_options(omarchy-xbox-accessories_core PUBLIC -Wall -Wextra)

add_executable(omarchy-xbox-accessories src/main.cpp src/resources.qrc)
target_link_libraries(omarchy-xbox-accessories PRIVATE omarchy-xbox-accessories_core)

# The tests load the real Main.qml, so they carry the resources too. Every
# file in tests/ is one test class, registered with tests/main.cpp.
enable_testing()
file(GLOB omarchy_xbox_accessories_tests CONFIGURE_DEPENDS tests/*.cpp tests/*.h)
add_executable(omarchy-xbox-accessories_tests ${omarchy_xbox_accessories_tests} src/resources.qrc)
target_link_libraries(omarchy-xbox-accessories_tests PRIVATE omarchy-xbox-accessories_core Qt6::Test)
add_test(NAME omarchy-xbox-accessories_tests COMMAND omarchy-xbox-accessories_tests)
set_tests_properties(omarchy-xbox-accessories_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
# The service and the udev rule only take effect from a package under /usr.
include(GNUInstallDirs)
install(TARGETS omarchy-xbox-accessories RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/omarchy-xbox-accessories.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/omarchy-xbox-accessories.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES share/omarchy-xbox-accessories.service DESTINATION lib/systemd/user)
install(FILES share/70-omarchy-xbox-accessories.rules DESTINATION lib/udev/rules.d)
# Omarchy draws the app icon in the theme's colors under its Arcade and
# Papercraft icon sets. It reads each set from $OMARCHY_PATH/icons/<set>, so
# under /usr these join Omarchy's own and need no file in the user's home.
install(DIRECTORY share/icons/ DESTINATION ${CMAKE_INSTALL_DATADIR}/omarchy/icons)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/omarchy-xbox-accessories)
