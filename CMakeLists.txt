cmake_minimum_required(VERSION 3.20)
project(aura_dashboard C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Find required libraries
find_package(PkgConfig REQUIRED)
pkg_check_modules(MICROHTTPD REQUIRED libmicrohttpd)

# Copy web assets to build directory
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/web/shaders)
file(COPY web/ DESTINATION ${CMAKE_BINARY_DIR}/web)

# Add executable
add_executable(${PROJECT_NAME}
        src/server.c
        src/system_info.c
)

# Include directories
target_include_directories(${PROJECT_NAME} PRIVATE src)

# Link libraries
target_link_libraries(${PROJECT_NAME} PRIVATE ${MICROHTTPD_LIBRARIES} m)

# Install target (optional)
install(TARGETS ${PROJECT_NAME} DESTINATION bin)