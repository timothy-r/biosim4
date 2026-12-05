cmake_minimum_required(VERSION 3.22.1)
project(BioSim4 VERSION 0.3.0)

set (
    lib_name
    biosim4_domain
)

FILE(GLOB sources ./src/*.cpp)

find_package(OpenMP REQUIRED COMPONENTS CXX)

add_library(${lib_name} ${sources})
target_sources(${lib_name} PRIVATE
    src/challenges/areaChallenges.cpp
    src/challenges/neighborhoodChallenges.cpp
    src/challenges/stepChallenges.cpp
    src/challenges/altruismChallenge.cpp
)
target_link_libraries(${lib_name} PUBLIC biosim4_common PRIVATE OpenMP::OpenMP_CXX)
