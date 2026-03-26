cmake_minimum_required(VERSION 3.16)
project(NexusGate LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Drogon CONFIG REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(HIREDIS REQUIRED hiredis)
pkg_check_modules(RABBITMQ REQUIRED librabbitmq)
pkg_check_modules(LIBPQ REQUIRED libpq)

add_executable(nexus_gate
    src/main.cpp
    src/common/config.cpp
    src/common/app_context.cpp
    src/security/auth.cpp
    src/security/rate_limiter.cpp
    src/gateway/submission_hub.cpp
    src/gateway/redis_bridge.cpp
    src/gateway/redis_publisher.cpp
    src/services/rabbitmq_publisher.cpp
    src/services/cluster_monitor.cpp
    src/services/easy_judger.cpp
    src/services/postgres_client.cpp
    src/services/problem_service.cpp
    src/services/submission_service.cpp
    src/services/task_router.cpp
    src/controllers/judge_controller.cpp
    src/controllers/problem_controller.cpp
    src/controllers/submission_ws_controller.cpp
)

target_include_directories(nexus_gate PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../NexusJudger/src
    ${HIREDIS_INCLUDE_DIRS}
    ${RABBITMQ_INCLUDE_DIRS}
    ${LIBPQ_INCLUDE_DIRS}
)

target_link_libraries(nexus_gate PRIVATE
    Drogon::Drogon
    ${HIREDIS_LIBRARIES}
    ${RABBITMQ_LIBRARIES}
    ${LIBPQ_LIBRARIES}
)

target_compile_options(nexus_gate PRIVATE
    ${HIREDIS_CFLAGS_OTHER}
    ${RABBITMQ_CFLAGS_OTHER}
    ${LIBPQ_CFLAGS_OTHER}
)

enable_testing()

add_executable(test_easy_judger
    tests/test_easy_judger.cpp
    src/services/easy_judger.cpp
)

target_include_directories(test_easy_judger PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../NexusJudger/src
)

add_test(NAME easy_judger COMMAND test_easy_judger)

add_executable(test_task_router
    tests/test_task_router.cpp
    src/services/task_router.cpp
)

target_include_directories(test_task_router PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../NexusJudger/src
)

add_test(NAME task_router COMMAND test_task_router)

add_executable(test_config_layering
    tests/test_config_layering.cpp
    src/common/config.cpp
)

target_include_directories(test_config_layering PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../NexusJudger/src
)

add_test(NAME config_layering COMMAND test_config_layering)

add_executable(test_problem_service
    tests/test_problem_service.cpp
    src/services/postgres_client.cpp
    src/services/problem_service.cpp
    src/services/easy_judger.cpp
)

target_include_directories(test_problem_service PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../NexusJudger/src
    ${LIBPQ_INCLUDE_DIRS}
)

target_link_libraries(test_problem_service PRIVATE ${LIBPQ_LIBRARIES})

add_test(NAME problem_service COMMAND test_problem_service)
