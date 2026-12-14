project(xlink2 CXX ASM)

add_library(xlink2 OBJECT)
add_subdirectory(include)
add_subdirectory(src)

target_compile_options(xlink2 PRIVATE -fno-exceptions)
target_compile_options(xlink2 PRIVATE -fno-strict-aliasing)
target_compile_options(xlink2 PRIVATE -Wall -Wextra -Wextra-semi)
target_compile_options(xlink2 PRIVATE -Wno-invalid-offsetof -Wno-sign-compare -Wno-unused-private-field)
target_include_directories(xlink2 PUBLIC include/)
target_include_directories(xlink2 PRIVATE ${CMAKE_SOURCE_DIR}/lib/aal/include ${CMAKE_SOURCE_DIR}/src)
target_include_directories(xlink2 PRIVATE ${CMAKE_SOURCE_DIR}/lib/NintendoSDK/include)

if(NOT TARGET sead)
  find_package(sead)
endif()
target_link_libraries(xlink2 PUBLIC sead)
