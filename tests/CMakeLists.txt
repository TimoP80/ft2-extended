# Unit tests for the platform-neutral file-format parsers. They deliberately
# do not link SDL2 or any platform code, so they build and run everywhere.

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

add_executable(test_xmv_chunk test_xmv_chunk.c ../src/ft2_xmv.c)
target_include_directories(test_xmv_chunk PRIVATE ../src)
add_test(NAME xmv_chunk COMMAND test_xmv_chunk)

add_executable(test_plugin_cache test_plugin_cache.c ../src/ft2_plugin_cache.c)
target_include_directories(test_plugin_cache PRIVATE ../src)
add_test(NAME plugin_cache COMMAND test_plugin_cache)
