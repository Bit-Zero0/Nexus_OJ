#include "services/rabbitmq_publisher.h"

#include <iostream>

#include <rabbitmq-c/amqp.h>
#include <rabbitmq-c/tcp_socket.h>

namespace nexus_gate {

namespace {

bool check_reply(amqp_rpc_reply_t reply, const char* action) {
    if (reply.reply_type == AMQP_RESPONSE_NORMAL) {
        return true;
    }

    std::cerr << "[NexusGate] RabbitMQ error during " << action << std::endl;
    return false;
}

}  // namespace

RabbitMqPublisher::RabbitMqPublisher(const RabbitMqConfig& config) : config_(config) {}

RabbitMqPublisher::~RabbitMqPublisher() {
    std::lock_guard<std::mutex> lock(mutex_);
    reset_connection();
}

bool RabbitMqPublisher::publish(const std::string& message) {
    return publish(message, config_.queue_name, config_.routing_key);
}

bool RabbitMqPublisher::publish(const std::string& message,
                                const std::string& queue_name,
                                const std::string& routing_key) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (publish_impl(message, queue_name, routing_key)) {
        return true;
    }
    reset_connection();
    return publish_impl(message, queue_name, routing_key);
}

bool RabbitMqPublisher::ensure_connected() {
    if (connection_ != nullptr && channel_open_) {
        return true;
    }

    auto* connection = amqp_new_connection();
    amqp_socket_t* socket = amqp_tcp_socket_new(connection);
    if (socket == nullptr) {
        std::cerr << "[NexusGate] Failed to create RabbitMQ socket" << std::endl;
        amqp_destroy_connection(connection);
        return false;
    }

    if (amqp_socket_open(socket, config_.host.c_str(), config_.port) != AMQP_STATUS_OK) {
        std::cerr << "[NexusGate] Failed to open RabbitMQ socket" << std::endl;
        amqp_destroy_connection(connection);
        return false;
    }

    if (!check_reply(amqp_login(connection,
                                "/",
                                0,
                                131072,
                                0,
                                AMQP_SASL_METHOD_PLAIN,
                                config_.user.c_str(),
                                config_.password.c_str()),
                     "login")) {
        amqp_destroy_connection(connection);
        return false;
    }

    amqp_channel_open(connection, 1);
    if (!check_reply(amqp_get_rpc_reply(connection), "open channel")) {
        amqp_connection_close(connection, AMQP_REPLY_SUCCESS);
        amqp_destroy_connection(connection);
        return false;
    }

    amqp_exchange_declare(connection,
                          1,
                          amqp_cstring_bytes(config_.exchange_name.c_str()),
                          amqp_cstring_bytes("direct"),
                          0,
                          1,
                          0,
                          0,
                          amqp_empty_table);
    if (!check_reply(amqp_get_rpc_reply(connection), "declare exchange")) {
        amqp_channel_close(connection, 1, AMQP_REPLY_SUCCESS);
        amqp_connection_close(connection, AMQP_REPLY_SUCCESS);
        amqp_destroy_connection(connection);
        return false;
    }

    connection_ = connection;
    channel_open_ = true;
    return true;
}

void RabbitMqPublisher::reset_connection() {
    if (connection_ == nullptr) {
        return;
    }

    auto* connection = static_cast<amqp_connection_state_t>(connection_);
    if (channel_open_) {
        amqp_channel_close(connection, 1, AMQP_REPLY_SUCCESS);
    }
    amqp_connection_close(connection, AMQP_REPLY_SUCCESS);
    amqp_destroy_connection(connection);
    connection_ = nullptr;
    channel_open_ = false;
}

bool RabbitMqPublisher::publish_impl(const std::string& message,
                                     const std::string& queue_name,
                                     const std::string& routing_key) {
    if (!ensure_connected()) {
        return false;
    }

    auto* connection = static_cast<amqp_connection_state_t>(connection_);

    const int publish_status = amqp_basic_publish(connection,
                                                  1,
                                                  amqp_cstring_bytes(config_.exchange_name.c_str()),
                                                  amqp_cstring_bytes(routing_key.c_str()),
                                                  0,
                                                  0,
                                                  nullptr,
                                                  amqp_cstring_bytes(message.c_str()));

    if (publish_status != AMQP_STATUS_OK) {
        std::cerr << "[NexusGate] Failed to publish judge task" << std::endl;
        return false;
    }

    return true;
}

}  // namespace nexus_gate
