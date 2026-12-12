file(GLOB SOURCE_FILES *.cpp)
file(GLOB HEADER_FILES *.h)
add_library(imgui ${SOURCE_FILES} ${HEADER_FILES})
set_target_properties(imgui PROPERTIES CMAKE_CXX_CLANG_TIDY "")
# Third party: the demo window uses sprintf, which macOS marks deprecated
if (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    set_source_files_properties(imgui_demo.cpp PROPERTIES
        COMPILE_OPTIONS "-Wno-deprecated-declarations")
endif()
