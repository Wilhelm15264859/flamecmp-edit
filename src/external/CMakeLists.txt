enable_language(CXX)

add_library(cpputils utils.cpp)
target_link_libraries(cpputils PRIVATE flameheaders stdc++)
