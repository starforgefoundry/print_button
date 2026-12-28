#include "server-address.h"

#include <algorithm>
#include <cctype>

namespace {
const std::string HTTPS = "https://";
const std::string HTTP = "http://";
const std::string TOKEN_SYMBOLS = "-._~+/=";
constexpr size_t MAX_PORT_DIGITS = 5;

bool startsWith(const std::string &text, const std::string &prefix) { return text.compare(0, prefix.size(), prefix) == 0; }

template <typename Predicate>
bool isFilledWith(const std::string &text, Predicate predicate) {
  return !text.empty() && std::all_of(text.begin(), text.end(), predicate);
}
}  // namespace

std::optional<std::string> normalizeServerAddress(const std::string &text, const std::string &plainHttpHost) {
  const bool secure = isSecureAddress(text);
  if (!secure && !startsWith(text, HTTP)) return std::nullopt;

  std::string address = text;
  if (address.back() == '/') address.pop_back();
  const std::string authority = address.substr(std::min(address.size(), (secure ? HTTPS : HTTP).size()));
  const size_t colon = authority.find(':');
  const std::string host = authority.substr(0, colon);

  if (!isFilledWith(host, [](unsigned char c) { return std::isalnum(c) || c == '.' || c == '-'; })) return std::nullopt;
  if (colon != std::string::npos) {
    const std::string port = authority.substr(colon + 1);
    if (port.size() > MAX_PORT_DIGITS || !isFilledWith(port, [](unsigned char c) { return std::isdigit(c); })) {
      return std::nullopt;
    }
  }
  if (!secure && host != plainHttpHost) return std::nullopt;
  return address;
}

bool isSecureAddress(const std::string &address) { return startsWith(address, HTTPS); }

bool isValidToken(const std::string &token) {
  return isFilledWith(token, [](unsigned char c) {
    return std::isalnum(c) || TOKEN_SYMBOLS.find(char(c)) != std::string::npos;
  });
}
