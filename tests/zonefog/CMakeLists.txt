cmake_minimum_required(VERSION 3.16)
project(ZoneFogTest LANGUAGES C CXX)

set(OPENGOTHIC_ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")
set(TEMPEST_ENGINE "${OPENGOTHIC_ROOT}/lib/Tempest/Engine")

set(ZK_BUILD_EXAMPLES OFF)
add_subdirectory("${OPENGOTHIC_ROOT}/lib/ZenKit" zenkit)

add_executable(ZoneFogTest main.cpp "${OPENGOTHIC_ROOT}/common/world/zonefog.cpp")
target_compile_features(ZoneFogTest PRIVATE cxx_std_20)
target_link_libraries(ZoneFogTest PRIVATE zenkit)
target_include_directories(ZoneFogTest PRIVATE "${OPENGOTHIC_ROOT}/common" "${TEMPEST_ENGINE}/include"
                           "${TEMPEST_ENGINE}" "${OPENGOTHIC_ROOT}/lib/ZenKit/include")

enable_testing()
add_test(NAME ZoneFog COMMAND ZoneFogTest)
