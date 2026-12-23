cmake_minimum_required(VERSION 3.21)
project(FightClub CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "ViceHook plugins are x64 only")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # no VC++ redist needed

set(VICEHOOK_SDK "${CMAKE_CURRENT_SOURCE_DIR}/sdk" CACHE PATH "ViceHook SDK folder (inc/ and lib/)")

add_library(FightClub SHARED src/fightclub.cpp)
set_target_properties(FightClub PROPERTIES SUFFIX ".asi")
target_include_directories(FightClub PRIVATE "${VICEHOOK_SDK}/inc")
target_link_libraries(FightClub PRIVATE "${VICEHOOK_SDK}/lib/ViceHook.lib")
target_compile_definitions(FightClub PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(FightClub PRIVATE /W4 /WX /utf-8)
add_custom_command(TARGET FightClub POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/sounds" "$<TARGET_FILE_DIR:FightClub>/FightClub")

enable_testing()
add_executable(fightclub_test tests/test_fightclub.cpp)
target_include_directories(fightclub_test PRIVATE "${VICEHOOK_SDK}/inc")
target_compile_definitions(fightclub_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN VICEHOOK_BUILDING)
target_compile_options(fightclub_test PRIVATE /W4 /WX /utf-8)
add_test(NAME fightclub COMMAND fightclub_test)
