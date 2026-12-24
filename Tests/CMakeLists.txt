cmake_minimum_required(VERSION 3.16)
project(RaceCoreTests CXX)
set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CORE ${CMAKE_CURRENT_SOURCE_DIR}/../Source/CarGame/RaceCore)
add_executable(race_core_tests race_core_tests.cpp
  ${CORE}/TrackModel.cpp ${CORE}/CourseMesh.cpp ${CORE}/CarSim.cpp ${CORE}/RaceSim.cpp
  ${CORE}/TrailerDirector.cpp)
target_include_directories(race_core_tests PRIVATE ${CORE})
target_compile_options(race_core_tests PRIVATE -Wall -Wextra -Wshadow -Werror)
enable_testing()
add_test(NAME race_core COMMAND race_core_tests)
