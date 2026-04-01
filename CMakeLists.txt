cmake_minimum_required(VERSION 3.22)

project(
  GroupChat
  VERSION 1.0
  DESCRIPTION "Networking assignment"
  LANGUAGES C)

#add_compile_options(-fsanitize=address)
#add_link_options(-fsanitize=address)

add_compile_options(-pthread)
add_link_options(-pthread)

add_executable(server src/server.c)
add_executable(client src/client.c)
