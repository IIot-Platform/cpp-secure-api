cmake_minimum_required(VERSION 3.14)
project(cpp-secure-api LANGUAGES CXX) 

set(CMAKE_CXX_STANDARD 17) 
set(CMAKE_CXX_STANDARD_REQUIRED ON) 

find_package(OpenSSL REQUIRED) 
find_package(nlohmann_json REQUIRED) 

add_executable(server server.cpp) 
target_link_libraries(server PRIVATE OpenSSL::SSL OpenSSL::Crypto nlohmann_json::nlohmann_json) 

add_executable(client client.cpp) 
target_link_libraries(client PRIVATE OpenSSL::SSL OpenSSL::Crypto nlohmann_json::nlohmann_json)
