find_package(OpenMP REQUIRED COMPONENTS CXX)
find_package(Threads REQUIRED)

add_library(biosim4_application
    src/configFileReader.cpp
    src/paramManager.cpp
    src/simulation.cpp
    src/simulationCommands.cpp
    src/videoSchedule.cpp
    src/worldBuilder.cpp
)
target_include_directories(biosim4_application PUBLIC include)
target_compile_options(biosim4_application PRIVATE -O3 -Wall -fexceptions)
target_link_libraries(biosim4_application PUBLIC biosim4_domain PRIVATE OpenMP::OpenMP_CXX Threads::Threads)
