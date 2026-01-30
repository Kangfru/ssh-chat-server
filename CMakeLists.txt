cmake_minimum_required(VERSION 4.1)
project(ssh-chat-server C)

set(CMAKE_C_STANDARD 11)

# libssh 찾기
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBSSH REQUIRED libssh)

# 소스 파일
set(SOURCES
    main.c
    client.c
    chat.c
    server.c
)

# 실행 파일
add_executable(ssh-chat-server ${SOURCES})

# 헤더 경로
target_include_directories(ssh-chat-server PRIVATE ${LIBSSH_INCLUDE_DIRS})

# 라이브러리 경로
target_link_directories(ssh-chat-server PRIVATE ${LIBSSH_LIBRARY_DIRS})

# 라이브러리 링크
target_link_libraries(ssh-chat-server
    ${LIBSSH_LIBRARIES}
    pthread
)
