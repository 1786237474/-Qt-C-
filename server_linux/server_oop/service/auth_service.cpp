#include "auth_service.h"

bool AuthService::registerUser(const std::string& account,
							   const std::string& password,
							   const std::string& nickname,
							   std::string& reason) const {
	return repo_.registerUser(account, password, nickname, reason);
}

bool AuthService::login(const std::string& account,
						const std::string& password,
						uint64_t& userId,
						LoginProfile& profile,
						std::string& reason) const {
	return repo_.login(account, password, userId, profile, reason);
}
