enable_language(CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(cpputils utils.cpp)
target_link_libraries(cpputils PRIVATE flameheaders stdc++)
