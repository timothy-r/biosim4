cmake_minimum_required(VERSION 3.22.1)
project(BioSim4 VERSION 0.3.0)

# include(CTest)
# enable_testing()

set (
    exe_name
    bio_tests
)

set(
    sources
    ../src/common/test/test_dir.cpp
    ../src/common/test/test_compass.cpp
    ../src/common/test/test_coord.cpp
    ../src/common/test/test_polar.cpp
    ../src/common/test/test_grid.cpp
    ../src/common/test/test_column.cpp
    ../src/common/test/test_createGridBarrierVisitor.cpp
    ../src/common/test/test_gridBuilder.cpp
    ../src/common/test/test_layer.cpp
    ../src/common/test/test_gridCircle.cpp
    ../src/common/test/test_random.cpp
    
    test_generation.cpp
    ../src/application/test/test_application.cpp
    ../src/presentation/test/test_presentation.cpp

    ../src/domain/test/test_challenge.cpp
    ../src/domain/test/test_helper.cpp
    ../src/domain/test/test_gene.cpp
    ../src/domain/test/test_connectionList.cpp
    ../src/domain/test/test_executeActions.cpp
    ../src/domain/test/test_neuralNet.cpp
    ../src/domain/test/test_neuralNetBuilder.cpp
    ../src/domain/test/test_genomeBuilder.cpp
    ../src/domain/test/test_genomeMutator.cpp
    ../src/domain/test/test_genome.cpp
    ../src/domain/test/test_individual.cpp
    ../src/domain/test/test_individualSensorContext.cpp
    ../src/domain/test/test_individualBuilder.cpp
    ../src/domain/test/test_parentSelector.cpp
    ../src/domain/test/test_people.cpp
    ../src/domain/test/test_signals.cpp

    )

SET(GCC_COVERAGE_COMPILE_FLAGS "-O3 -Wall -fexceptions -fopenmp")
SET(GCC_COVERAGE_LINK_FLAGS    "-lpthread -O3 -lz -lgomp")

SET(CMAKE_CXX_FLAGS  "${CMAKE_CXX_FLAGS} ${GCC_COVERAGE_COMPILE_FLAGS}")
SET(CMAKE_EXE_LINKER_FLAGS  "${CMAKE_EXE_LINKER_FLAGS} ${GCC_COVERAGE_LINK_FLAGS}")
set( CMAKE_VERBOSE_MAKEFILE on )

include(FetchContent)

FetchContent_Declare(
  Catch2
  GIT_REPOSITORY https://github.com/catchorg/Catch2.git
  GIT_TAG        v3.16.0
)

FetchContent_MakeAvailable(Catch2)

find_package(OpenCV REQUIRED COMPONENTS core imgcodecs videoio)

add_executable(${exe_name} ${sources})
target_include_directories(${exe_name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" ${OpenCV_INCLUDE_DIRS})
target_link_libraries(${exe_name} PRIVATE biosim4_presentation Catch2::Catch2WithMain ${OpenCV_LIBS})

install(TARGETS ${exe_name} DESTINATION bin)
