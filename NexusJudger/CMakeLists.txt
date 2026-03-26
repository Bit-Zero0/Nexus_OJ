cmake_minimum_required(VERSION 3.16)

project(NexusJudger LANGUAGES CXX)

if(POLICY CMP0167)
    cmake_policy(SET CMP0167 NEW)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(NEXUS_JUDGER_BUILD_TESTS "Build local NexusJudger test binaries" OFF)

find_package(Threads REQUIRED)
find_package(Boost REQUIRED COMPONENTS system filesystem thread)
find_package(PkgConfig REQUIRED)

pkg_check_modules(HIREDIS REQUIRED hiredis)
pkg_check_modules(LIBSECCOMP REQUIRED libseccomp)
pkg_check_modules(RABBITMQ rabbitmq)
if(NOT RABBITMQ_FOUND)
    pkg_check_modules(RABBITMQ REQUIRED librabbitmq)
endif()

add_executable(nexus_judger
    src/main.cpp
    src/common/config.cpp
    src/core/task_dispatcher.cpp
    src/core/acm_handler.cpp
    src/core/functional_handler.cpp
    src/core/validator.cpp
    src/execution/cgroup_config.cpp
    src/execution/compiler.cpp
    src/execution/rlimit_applier.cpp
    src/execution/sandbox_runner.cpp
    src/execution/seccomp_rules.cpp
    src/mq/rabbitmq_consumer.cpp
    src/services/redis_manager.cpp
    src/services/node_reporter.cpp
    src/utils/file_utils.cpp
    src/utils/logger.cpp
    src/codegen/code_generator.cpp
    src/codegen/languages/cpp_generator.cpp
    src/codegen/languages/python_generator.cpp
)

target_include_directories(nexus_judger
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${Boost_INCLUDE_DIRS}
        ${HIREDIS_INCLUDE_DIRS}
        ${RABBITMQ_INCLUDE_DIRS}
        ${LIBSECCOMP_INCLUDE_DIRS}
)

target_compile_options(nexus_judger PRIVATE -Wall -Wextra -Wpedantic)

target_link_libraries(nexus_judger
    PRIVATE
        Threads::Threads
        Boost::system
        Boost::filesystem
        Boost::thread
        ${HIREDIS_LIBRARIES}
        ${RABBITMQ_LIBRARIES}
        ${LIBSECCOMP_LIBRARIES}
)

if(NEXUS_JUDGER_BUILD_TESTS)
    add_executable(test_mq_judger
        test/test_mq_judger.cpp
        src/common/config.cpp
        src/core/task_dispatcher.cpp
        src/core/acm_handler.cpp
        src/core/functional_handler.cpp
        src/core/validator.cpp
        src/execution/cgroup_config.cpp
        src/execution/compiler.cpp
        src/execution/rlimit_applier.cpp
        src/execution/sandbox_runner.cpp
        src/execution/seccomp_rules.cpp
        src/mq/rabbitmq_consumer.cpp
        src/services/redis_manager.cpp
        src/services/node_reporter.cpp
        src/utils/file_utils.cpp
        src/utils/logger.cpp
        src/codegen/code_generator.cpp
        src/codegen/languages/cpp_generator.cpp
        src/codegen/languages/python_generator.cpp
    )

    target_include_directories(test_mq_judger
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${Boost_INCLUDE_DIRS}
            ${HIREDIS_INCLUDE_DIRS}
            ${RABBITMQ_INCLUDE_DIRS}
            ${LIBSECCOMP_INCLUDE_DIRS}
    )

    target_compile_options(test_mq_judger PRIVATE -Wall -Wextra -Wpedantic)

    target_link_libraries(test_mq_judger
        PRIVATE
            Threads::Threads
            Boost::system
            Boost::filesystem
            Boost::thread
            ${HIREDIS_LIBRARIES}
            ${RABBITMQ_LIBRARIES}
            ${LIBSECCOMP_LIBRARIES}
    )
endif()
