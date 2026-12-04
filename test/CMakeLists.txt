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
    
    ../src/common/src/polar.cpp
    ../src/common/src/coord.cpp 
    ../src/common/src/dir.cpp
    ../src/common/src/column.cpp
    ../src/common/src/layer.cpp
    ../src/common/src/gridCircle.cpp
    ../src/common/src/gridRectangle.cpp
    ../src/common/src/grid.cpp
    ../src/common/src/createGridBarrierVisitor.cpp
    ../src/common/src/gridShapeFactory.cpp
    ../src/common/src/gridBuilder.cpp
    ../src/common/src/gridShape.cpp
    ../src/common/src/gridLocationVisitor.cpp 
    
    ../src/common/src/random.cpp
    ../src/common/src/dirFactory.cpp
    ../src/analysis.cpp
    ../src/imageWriter.cpp
    ../src/params.cpp
    ../src/simulation.cpp
    test_generation.cpp
    

    ../src/domain/src/gene.cpp
    ../src/domain/src/connectionList.cpp
    ../src/domain/src/executeActions.cpp
    ../src/domain/src/genomeBuilder.cpp
    ../src/domain/src/genome.cpp
    ../src/domain/src/individual.cpp
    ../src/domain/src/individualBuilder.cpp
    ../src/domain/src/people.cpp
    ../src/domain/src/signals.cpp
    ../src/domain/src/individualSensorContext.cpp
    ../src/domain/src/neuralNet.cpp

    ../src/domain/test/test_helper.cpp
    ../src/domain/test/test_gene.cpp
    ../src/domain/test/test_connectionList.cpp
    ../src/domain/test/test_executeActions.cpp
    ../src/domain/test/test_neuralNet.cpp
    ../src/domain/test/test_genomeBuilder.cpp
    ../src/domain/test/test_genome.cpp
    ../src/domain/test/test_individual.cpp
    ../src/domain/test/test_individualBuilder.cpp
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

find_package(OpenCV REQUIRED)

add_executable(${exe_name} ${sources})
target_include_directories(${exe_name} PRIVATE ${OpenCV_INCLUDE_DIRS})
target_link_libraries(${exe_name} PRIVATE Catch2::Catch2WithMain ${OpenCV_LIBS})

install(TARGETS ${exe_name} DESTINATION bin)