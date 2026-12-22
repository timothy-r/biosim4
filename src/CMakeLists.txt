add_subdirectory(common)
add_subdirectory(domain)
add_subdirectory(application)
add_subdirectory(presentation)

find_package(Threads REQUIRED)

add_executable(biosim4 main.cpp simulationControlSocket.cpp)
target_compile_options(biosim4 PRIVATE -O3 -Wall -fexceptions)
target_link_libraries(biosim4 PRIVATE biosim4_presentation Threads::Threads)

install(TARGETS biosim4 DESTINATION bin)

set(CPACK_PROJECT_NAME ${PROJECT_NAME})
set(CPACK_PROJECT_VERSION ${PROJECT_VERSION})
include(CPack)
