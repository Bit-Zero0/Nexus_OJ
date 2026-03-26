#pragma once

#include <drogon/WebSocketController.h>

namespace nexus_gate {

class SubmissionWsController : public drogon::WebSocketController<SubmissionWsController> {
public:
    WS_PATH_LIST_BEGIN
    WS_ADD_PATH_VIA_REGEX(R"(^/ws/v1/submission(?:/[^/?]+)?$)", drogon::Get);
    WS_PATH_LIST_END

    void handleNewMessage(const drogon::WebSocketConnectionPtr& wsConnPtr,
                          std::string&& message,
                          const drogon::WebSocketMessageType& type) override;

    void handleNewConnection(const drogon::HttpRequestPtr& req,
                             const drogon::WebSocketConnectionPtr& wsConnPtr) override;

    void handleConnectionClosed(const drogon::WebSocketConnectionPtr& wsConnPtr) override;
};

}  // namespace nexus_gate
