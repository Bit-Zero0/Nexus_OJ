#include <iostream>
#include <amqp.h>
#include <amqp_tcp_socket.h>
#include <amqp_framing.h>
#include <string>
#include "../src/utils/json.hpp"

using json = nlohmann::json;

int main() {
    std::string host = "127.0.0.1";
    int port = 5672;
    std::string user = "guest";
    std::string password = "guest";
    std::string queue_name = "judge_tasks";

    amqp_connection_state_t conn = amqp_new_connection();
    amqp_socket_t* socket = amqp_tcp_socket_new(conn);
    if (amqp_socket_open(socket, host.c_str(), port)) {
        std::cerr << "Failed to open socket" << std::endl;
        return 1;
    }

    amqp_login(conn, "/", 0, 131072, 0, AMQP_SASL_METHOD_PLAIN, user.c_str(), password.c_str());
    amqp_channel_open(conn, 1);

    json task = {
        {"submission_id", "SUB_MQ_CPP_002"},
        {"question_id", "1"},
        {"judge_mode", "acm"},
        {"job_type", "submission"},
        {"language", "cpp"},
        {"code", "#include <iostream>\nint main() { int a, b; std::cin >> a >> b; std::cout << a + b << std::endl; return 0; }"},
        {"rlimit", {
            {"max_mem_limit_mb", 128},
            {"max_time_limit_sec", 1},
            {"max_stack_limit_mb", 16},
            {"max_process_num_limit", 10},
            {"max_fd_num_limit", 10},
            {"max_cpu_time", 1000}
        }},
        {"testcases_json", "[{\"input\":\"1 2\\n\", \"output\":\"3\\n\"}, {\"input\":\"10 20\\n\", \"output\":\"30\\n\"}]"}
    };

    std::string body = task.dump();
    amqp_basic_publish(conn, 1, amqp_empty_bytes, amqp_cstring_bytes(queue_name.c_str()), 0, 0, nullptr, amqp_cstring_bytes(body.c_str()));

    std::cout << " [x] Sent C++ test task" << std::endl;

    amqp_channel_close(conn, 1, AMQP_REPLY_SUCCESS);
    amqp_connection_close(conn, AMQP_REPLY_SUCCESS);
    amqp_destroy_connection(conn);

    return 0;
}
