cmake_minimum_required(VERSION 3.16)

project(chat_server_oop LANGUAGES CXX)

enable_testing()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# [修改] 不再依赖 pkg-config，直接查找头文件和库，避免系统缺少 PKG_CONFIG_EXECUTABLE。
find_path(MYSQL_INCLUDE_DIR mysql/mysql.h)
find_library(MYSQL_LIBRARY mysqlclient)

find_path(SODIUM_INCLUDE_DIR sodium.h)
find_library(SODIUM_LIBRARY sodium)

if (NOT MYSQL_INCLUDE_DIR OR NOT MYSQL_LIBRARY)
    message(FATAL_ERROR "MySQL 开发库未找到，请安装 libmysqlclient-dev")
endif()

if (NOT SODIUM_INCLUDE_DIR OR NOT SODIUM_LIBRARY)
    message(FATAL_ERROR "libsodium 开发库未找到，请安装 libsodium-dev")
endif()

add_executable(chat_server_oop
    server_oop/src/main.cpp
    server_oop/net/chat_server.cpp
    server_oop/net/static_file_server.cpp
    server_oop/repository/user_repository.cpp
    server_oop/protocol/request_parser.cpp
    server_oop/protocol/response_builder.cpp
    server_oop/common/simple_json.cpp
    server_oop/common/logger.cpp
    server_oop/db/mysql_connection.cpp
    server_oop/db/transaction.cpp
    server_oop/repository/conversation_repository.cpp
    server_oop/repository/message_repository.cpp
    server_oop/repository/friendship_repository.cpp
    server_oop/repository/auth_repository.cpp
    server_oop/repository/profile_repository.cpp
    server_oop/service/auth_service.cpp
    server_oop/service/friend_service.cpp
    server_oop/service/conversation_service.cpp
    server_oop/service/message_service.cpp
    server_oop/service/profile_service.cpp
)

target_include_directories(chat_server_oop
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        server_oop/include
        server_oop/net
        server_oop/protocol
        server_oop/repository
        server_oop/common
        server_oop/db
        server_oop/service
        ${MYSQL_INCLUDE_DIR}
        ${SODIUM_INCLUDE_DIR}
)

target_link_libraries(chat_server_oop PRIVATE
    ${MYSQL_LIBRARY}
    ${SODIUM_LIBRARY}
)

add_executable(server_oop_integration_test
    tests/server_oop_integration_test.cpp
    server_oop/repository/user_repository.cpp
    server_oop/repository/auth_repository.cpp
    server_oop/repository/profile_repository.cpp
    server_oop/repository/conversation_repository.cpp
    server_oop/repository/message_repository.cpp
    server_oop/common/simple_json.cpp
    server_oop/common/logger.cpp
    server_oop/db/mysql_connection.cpp
    server_oop/db/transaction.cpp
)

target_include_directories(server_oop_integration_test
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        server_oop/include
        server_oop/repository
        server_oop/common
        server_oop/protocol
        server_oop/db
        ${MYSQL_INCLUDE_DIR}
        ${SODIUM_INCLUDE_DIR}
)

target_link_libraries(server_oop_integration_test PRIVATE
    ${MYSQL_LIBRARY}
    ${SODIUM_LIBRARY}
)

add_test(NAME server_oop_integration_test COMMAND server_oop_integration_test)

add_executable(request_parser_test
    tests/request_parser_test.cpp
    server_oop/protocol/request_parser.cpp
)

target_include_directories(request_parser_test
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        server_oop/protocol
)

add_test(NAME request_parser_test COMMAND request_parser_test)
