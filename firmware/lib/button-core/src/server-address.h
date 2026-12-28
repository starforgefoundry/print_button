#pragma once

#include <optional>
#include <string>

std::optional<std::string> normalizeServerAddress(const std::string &text, const std::string &plainHttpHost);
bool isSecureAddress(const std::string &address);
bool isValidToken(const std::string &token);
