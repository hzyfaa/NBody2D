cmake_minimum_required(VERSION 3.28)
project(NBody LANGUAGES CXX)

# Set output directory for the binary
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Threads REQUIRED)

# Fetch SFML 2.6.x
include(FetchContent)
set(SFML_BUILD_AUDIO OFF CACHE BOOL "Build SFML's Audio module")
set(SFML_BUILD_NETWORK OFF CACHE BOOL "Build SFML's Network module")
FetchContent_Declare(SFML
    GIT_REPOSITORY https://github.com/SFML/SFML.git
    GIT_TAG 05cea679aa29733c92f77d8b341994abda9e576e
    EXCLUDE_FROM_ALL
    SYSTEM
)
FetchContent_MakeAvailable(SFML)

# Embed Thatcher Ulrich's public-domain Tuffy font from the SFML examples.
set(font_path "${sfml_SOURCE_DIR}/examples/tennis/resources/tuffy.ttf")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${font_path}")
file(READ "${font_path}" font_bytes HEX)
string(REGEX REPLACE "(..)" "0x\\1," font_bytes "${font_bytes}")
file(CONFIGURE OUTPUT generated/BodyInfoFont.h
     CONTENT "constexpr unsigned char body_info_font[] = {@font_bytes@};\n")

# Grab all source files
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)

# Create executable
add_executable(NBody ${SOURCES})

# Include the header files
target_include_directories(NBody PRIVATE
  include "${CMAKE_CURRENT_BINARY_DIR}/generated"
)

# Link SFML
target_link_libraries(NBody PRIVATE sfml-graphics sfml-window sfml-system
                                    Threads::Threads)

include(CTest)
if(BUILD_TESTING)
  # Debug, sanitizer and shared CI runs can need a longer limit.
  set(NBODY_TEST_TIMEOUT 5 CACHE STRING "Per-test time limit in seconds")
  # Builds tests/<name>.cpp with the listed sources, compiled for that target.
  function(add_nbody_test name)
    add_executable(${name} tests/${name}.cpp ${ARGN})
    target_include_directories(${name} PRIVATE include)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${NBODY_TEST_TIMEOUT})
  endfunction()

  set(tree_sources src/Quad.cpp src/Quadtree.cpp)
  set(simulation_sources ${tree_sources} src/Simulation.cpp)
  set(control_sources src/Camera.cpp src/InteractionController.cpp
                      src/BodyPanel.cpp)

  add_nbody_test(QuadtreeInsertion ${tree_sources})
  add_nbody_test(QuadtreeGeometry ${tree_sources})
  add_nbody_test(QuadtreeTraversal ${tree_sources})
  add_nbody_test(CollisionPairs ${tree_sources})
  add_nbody_test(CollisionContacts ${simulation_sources})
  add_nbody_test(SimultaneousContacts ${simulation_sources})
  add_nbody_test(VerletInitialization ${simulation_sources})
  add_nbody_test(PhysicsValidation ${simulation_sources} src/Scenarios.cpp)
  add_nbody_test(DeterministicWork ${simulation_sources}
                 src/ParallelExecutor.cpp src/Scenarios.cpp)
  add_nbody_test(FixedStepScheduler)
  add_nbody_test(WorkPartition)
  add_nbody_test(ParallelExecutor src/ParallelExecutor.cpp)
  add_nbody_test(Scenarios src/Scenarios.cpp src/Startup.cpp)
  add_nbody_test(CameraZoom ${control_sources})
  # BodySelection also checks the renderer's value formatting.
  add_nbody_test(BodySelection ${control_sources} src/Renderer.cpp
                 ${simulation_sources} src/ParallelExecutor.cpp)
  add_nbody_test(AppControls ${control_sources} ${simulation_sources}
                 src/ParallelExecutor.cpp)

  foreach(test_name IN ITEMS DeterministicWork ParallelExecutor BodySelection
                             AppControls)
    target_link_libraries(${test_name} PRIVATE Threads::Threads)
  endforeach()
  foreach(test_name IN ITEMS CameraZoom BodySelection AppControls)
    target_link_libraries(${test_name} PRIVATE sfml-graphics sfml-window
                                               sfml-system)
  endforeach()
  target_include_directories(BodySelection PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
  )
endif()
