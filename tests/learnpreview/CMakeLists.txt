cmake_minimum_required(VERSION 3.16)
project(LearnPreviewTest LANGUAGES C CXX)

set(OPENGOTHIC_ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")

set(ZK_BUILD_EXAMPLES OFF)
add_subdirectory("${OPENGOTHIC_ROOT}/lib/ZenKit" zenkit)

# learnpreview-test <GOTHIC.DAT or a .vdf/.mod with it> [name of the dat in the archive] [-v]
add_executable(LearnPreviewTest main.cpp "${OPENGOTHIC_ROOT}/common/game/learnpreview.cpp")
target_compile_features(LearnPreviewTest PRIVATE cxx_std_20)
target_link_libraries(LearnPreviewTest PRIVATE zenkit)
target_include_directories(LearnPreviewTest PRIVATE "${OPENGOTHIC_ROOT}/common" "${OPENGOTHIC_ROOT}/lib/ZenKit/include")
