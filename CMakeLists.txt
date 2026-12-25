cmake_minimum_required(VERSION 3.28)
project(NBody LANGUAGES CXX)

# Set output directory for the binary
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# Use C++20 (you can drop to 17 if you prefer)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Threads REQUIRED)

# Fetch SFML 2.6.x
include(FetchContent)
FetchContent_Declare(SFML
    GIT_REPOSITORY https://github.com/SFML/SFML.git
    GIT_TAG 2.6.x
    GIT_SHALLOW ON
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
  foreach(test_name IN ITEMS QuadtreeInsertion QuadtreeGeometry QuadtreeTraversal
                             CollisionPairs CollisionContacts SimultaneousContacts
                             VerletInitialization PhysicsValidation DeterministicWork)
    add_executable(${test_name}
      tests/${test_name}.cpp
      src/Quad.cpp
      src/Quadtree.cpp
    )
    target_include_directories(${test_name} PRIVATE include)
    add_test(NAME ${test_name} COMMAND ${test_name})
    set_tests_properties(${test_name} PROPERTIES TIMEOUT 5)
  endforeach()
  target_sources(CollisionContacts PRIVATE src/Simulation.cpp)
  target_sources(SimultaneousContacts PRIVATE src/Simulation.cpp)
  target_sources(VerletInitialization PRIVATE src/Simulation.cpp)
  target_sources(PhysicsValidation PRIVATE src/Simulation.cpp src/Scenarios.cpp)
  target_sources(DeterministicWork PRIVATE src/Simulation.cpp src/ParallelExecutor.cpp
                                           src/Scenarios.cpp)
  target_link_libraries(DeterministicWork PRIVATE Threads::Threads)

  foreach(test_name IN ITEMS FixedStepScheduler WorkPartition ParallelExecutor Scenarios)
    add_executable(${test_name} tests/${test_name}.cpp)
    target_include_directories(${test_name} PRIVATE include)
    add_test(NAME ${test_name} COMMAND ${test_name})
    set_tests_properties(${test_name} PROPERTIES TIMEOUT 5)
  endforeach()
  target_sources(ParallelExecutor PRIVATE src/ParallelExecutor.cpp)
  target_sources(Scenarios PRIVATE src/Scenarios.cpp src/Startup.cpp)
  target_link_libraries(ParallelExecutor PRIVATE Threads::Threads)

  foreach(test_name IN ITEMS CameraZoom BodySelection AppControls)
    add_executable(${test_name} tests/${test_name}.cpp src/Camera.cpp
                   src/InteractionController.cpp src/BodyPanel.cpp)
    target_include_directories(${test_name} PRIVATE
      include "${CMAKE_CURRENT_BINARY_DIR}/generated"
    )
    target_link_libraries(${test_name} PRIVATE sfml-graphics sfml-window sfml-system)
    add_test(NAME ${test_name} COMMAND ${test_name})
    set_tests_properties(${test_name} PROPERTIES TIMEOUT 5)
  endforeach()
  # BodySelection also checks the renderer's value formatting.
  target_sources(BodySelection PRIVATE src/Renderer.cpp)
  foreach(test_name IN ITEMS BodySelection AppControls)
    target_sources(${test_name} PRIVATE src/Simulation.cpp src/Quad.cpp src/Quadtree.cpp
                                        src/ParallelExecutor.cpp)
    target_link_libraries(${test_name} PRIVATE Threads::Threads)
  endforeach()
endif()
