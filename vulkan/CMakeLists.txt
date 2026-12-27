cmake_minimum_required(VERSION 3.20)
project(relocation_vulkan LANGUAGES CXX)

find_package(Vulkan 1.2 REQUIRED)
find_program(GLSLC glslc REQUIRED)
set(shaders relocation_compressed relocation_memmove relocation_chain rotation_tiled cooperative relocation_wave)
set(compiled_shaders)
foreach(shader IN LISTS shaders)
  set(output "${CMAKE_CURRENT_BINARY_DIR}/${shader}.inc")
  add_custom_command(OUTPUT "${output}"
    COMMAND "${GLSLC}" --target-env=vulkan1.2 -O -mfmt=c
            "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${shader}.comp" -o "${output}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${shader}.comp"
    VERBATIM)
  list(APPEND compiled_shaders "${output}")
endforeach()

function(compile_variant name source)
  set(output "${CMAKE_CURRENT_BINARY_DIR}/${name}.inc")
  add_custom_command(OUTPUT "${output}"
    COMMAND "${GLSLC}" --target-env=vulkan1.2 -O -mfmt=c ${ARGN}
            "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${source}.comp" -o "${output}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${source}.comp"
    VERBATIM)
  set(compiled_shaders ${compiled_shaders} "${output}" PARENT_SCOPE)
endfunction()
compile_variant(move4 relocation_memmove -DQUAD)
compile_variant(chain4 relocation_chain -DQUAD)
compile_variant(relocation_shared relocation_compressed -DSHARED_DAG)
compile_variant(relocation_shared_small relocation_compressed -DSHARED_DAG -DSMALL_SHARED_GROUP)
compile_variant(relocation_shared_compact relocation_compressed -DSHARED_DAG -DSMALL_SHARED_GROUP -DSHORT_CURSOR)

add_library(relocation_vulkan STATIC
  ranges.cpp compressed_relocation.cpp compressed_relocation_program.cpp
  device.cpp record.cpp cooperative.cpp ${compiled_shaders})
target_compile_features(relocation_vulkan PUBLIC cxx_std_20)
target_include_directories(relocation_vulkan PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
  PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(relocation_vulkan PUBLIC Vulkan::Vulkan)

add_executable(relocation_vk_example example.cpp)
target_link_libraries(relocation_vk_example PRIVATE relocation_vulkan)

enable_testing()
add_executable(relocation_vk_tests tests.cpp)
target_link_libraries(relocation_vk_tests PRIVATE relocation_vulkan)
add_test(NAME relocation_vk_tests COMMAND relocation_vk_tests)

add_executable(relocation_vk_bench bench.cpp)
target_link_libraries(relocation_vk_bench PRIVATE relocation_vulkan)
