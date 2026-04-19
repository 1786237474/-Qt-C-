#include "profile_service.h"

#include <array>
#include <cctype>

namespace {

bool isBirthdayFormatValid(const std::string& s) {
    if (s.empty()) return true;
    if (s.size() != 10) return false;
    for (size_t i = 0; i < s.size(); ++i) {
        if (i == 4 || i == 7) {
            if (s[i] != '-') return false;
        } else if (std::isdigit(static_cast<unsigned char>(s[i])) == 0) {
            return false;
        }
    }

    const int y = std::stoi(s.substr(0, 4));
    const int m = std::stoi(s.substr(5, 2));
    const int d = std::stoi(s.substr(8, 2));
    if (y < 1900 || y > 2200 || m < 1 || m > 12 || d < 1) return false;

    static const std::array<int, 12> mdays = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int maxDay = mdays[static_cast<size_t>(m - 1)];
    const bool leap = ((y % 4 == 0 && y % 100 != 0) || (y % 400 == 0));
    if (m == 2 && leap) maxDay = 29;
    return d <= maxDay;
}

}  // namespace

bool ProfileService::getProfile(uint64_t userId, std::string& outJson, std::string& reason) const {
    return repo_.getUserProfile(userId, outJson, reason);
}

bool ProfileService::updateProfile(uint64_t userId,
                                   const protocol::ProfileUpdateReq& req,
                                   std::string& outJson,
                                   std::string& reason) const {
    if (req.hasNickname && (req.nickname.empty() || req.nickname.size() > 36)) {
        reason = protocol::code::INVALID_NICKNAME;
        return false;
    }
    if (req.hasSignature && req.signature.size() > 80) {
        reason = protocol::code::INVALID_SIGNATURE;
        return false;
    }
    if (req.hasAvatarUrl && req.avatarUrl.size() > 255) {
        reason = protocol::code::INVALID_AVATAR;
        return false;
    }
    if (req.hasGender && !(req.gender == "unknown" || req.gender == "male" || req.gender == "female")) {
        reason = protocol::code::INVALID_GENDER;
        return false;
    }
    if (req.hasBirthday && !isBirthdayFormatValid(req.birthday)) {
        reason = protocol::code::INVALID_BIRTHDAY;
        return false;
    }
    if (req.hasCountry && req.country.size() > 64) {
        reason = protocol::code::BAD_PAYLOAD;
        return false;
    }
    if (req.hasProvince && req.province.size() > 64) {
        reason = protocol::code::BAD_PAYLOAD;
        return false;
    }
    if (req.hasCity && req.city.size() > 64) {
        reason = protocol::code::BAD_PAYLOAD;
        return false;
    }

    return repo_.updateUserProfile(userId, req, outJson, reason);
}

bool ProfileService::uploadAvatar(uint64_t userId,
                                  const protocol::AvatarUploadReq& req,
                                  std::string& outJson,
                                  std::string& reason) const {
    static constexpr size_t kMaxBase64Size = 3 * 1024 * 1024;
    if (req.contentBase64.empty()) {
        reason = protocol::code::INVALID_AVATAR;
        return false;
    }
    if (req.contentBase64.size() > kMaxBase64Size) {
        reason = protocol::code::AVATAR_TOO_LARGE;
        return false;
    }

    return repo_.saveAvatar(userId, req, outJson, reason);
}

bool ProfileService::getGroupProfile(uint64_t userId,
                                     uint64_t conversationId,
                                     std::string& outJson,
                                     std::string& reason) const {
    return repo_.getGroupProfile(userId, conversationId, outJson, reason);
}
