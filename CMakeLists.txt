cmake_minimum_required(VERSION 3.20)
project(OpenIWEngine VERSION 0.2.0 LANGUAGES CXX)

include(CTest)
add_library(openiw_core STATIC src/install_layout.cpp src/assets.cpp)
target_include_directories(openiw_core PUBLIC include)
target_compile_features(openiw_core PUBLIC cxx_std_20)
set_target_properties(openiw_core PROPERTIES CXX_EXTENSIONS OFF)

if(MSVC)
    target_compile_options(openiw_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(openiw_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(openiw-inspect src/main.cpp)
target_link_libraries(openiw-inspect PRIVATE openiw_core)

if(BUILD_TESTING)
    add_executable(openiw_layout_test tests/install_layout_test.cpp)
    target_link_libraries(openiw_layout_test PRIVATE openiw_core)
    add_test(NAME install_layout COMMAND openiw_layout_test)
    add_executable(openiw_assets_test tests/assets_test.cpp)
    target_link_libraries(openiw_assets_test PRIVATE openiw_core)
    add_test(NAME asset_catalog COMMAND openiw_assets_test)
endif()

include(cmake/OpenAssetTools.cmake)
