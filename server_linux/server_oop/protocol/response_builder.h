#pragma once

#include <string>

#include "protocol_types.h"
#include "user_repository.h"

namespace protocol {

class ResponseBuilder {
public:
    static std::string envelope(bool ok,
                                const std::string& code,
                                const std::string& message,
                                const std::string& dataJson,
                                bool dataIsNull);

    static std::string ok(const std::string& dataJson);
    static std::string err(const std::string& code, const std::string& message);
    static std::string event(const std::string& event, const std::string& dataJson);

    static std::string loginOkPayload(const LoginProfile& profile);
    static std::string jsonEscape(const std::string& s);
};

}  // namespace protocol
