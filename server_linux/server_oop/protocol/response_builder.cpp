#include "response_builder.h"

#include "simple_json.h"

namespace protocol {

std::string ResponseBuilder::jsonEscape(const std::string& s) {
    return simple_json::escape(s);
}

std::string ResponseBuilder::envelope(bool ok,
                                      const std::string& code,
                                      const std::string& message,
                                      const std::string& dataJson,
                                      bool dataIsNull) {
    return simple_json::obj({
        {"ok", simple_json::boolean(ok)},
        {"code", simple_json::str(code)},
        {"message", simple_json::str(message)},
        {"data", dataIsNull ? simple_json::nullv() : dataJson},
    });
}

std::string ResponseBuilder::ok(const std::string& dataJson) {
    return envelope(true, code::OK, "", dataJson, false);
}

std::string ResponseBuilder::err(const std::string& code, const std::string& message) {
    return envelope(false, code, message, "", true);
}

std::string ResponseBuilder::event(const std::string& event, const std::string& dataJson) {
    return simple_json::obj({
        {"event", simple_json::str(event)},
        {"data", dataJson},
    });
}

std::string ResponseBuilder::loginOkPayload(const LoginProfile& profile) {
    return simple_json::obj({
        {"user_id", simple_json::num(profile.userId)},
        {"account", simple_json::str(profile.account)},
        {"nickname", simple_json::str(profile.nickname)},
        {"signature", simple_json::str(profile.signature)},
        {"avatar", simple_json::str(profile.avatar)},
        {"avatar_url", simple_json::str(profile.avatarUrl)},
        {"gender", simple_json::str(profile.gender)},
        {"birthday", simple_json::str(profile.birthday)},
        {"country", simple_json::str(profile.country)},
        {"province", simple_json::str(profile.province)},
        {"city", simple_json::str(profile.city)},
    });
}

}  // namespace protocol
