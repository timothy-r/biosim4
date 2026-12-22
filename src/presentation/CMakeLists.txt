find_package(OpenCV REQUIRED)
find_package(OpenMP REQUIRED COMPONENTS CXX)
find_package(Threads REQUIRED)
find_package(ZLIB REQUIRED)

add_library(biosim4_presentation
    src/analysis.cpp
    src/imageWriter.cpp
    src/liveFramePublisher.cpp
    src/simulationPresentation.cpp
)
target_include_directories(biosim4_presentation
    PUBLIC include
    PRIVATE ${OpenCV_INCLUDE_DIRS}
)
target_compile_options(biosim4_presentation PRIVATE -O3 -Wall -fexceptions)
target_link_libraries(biosim4_presentation
    PUBLIC biosim4_application
    PRIVATE ${OpenCV_LIBS} OpenMP::OpenMP_CXX Threads::Threads ZLIB::ZLIB
)
