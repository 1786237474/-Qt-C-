#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace simple_json {

using Field = std::pair<std::string, std::string>;

std::string escape(const std::string& s);
std::string str(const std::string& s);
std::string num(uint64_t v);
std::string num(int v);
std::string boolean(bool v);
std::string nullv();
std::string obj(const std::vector<Field>& fields);
std::string arr(const std::vector<std::string>& items);

}  // namespace simple_json
