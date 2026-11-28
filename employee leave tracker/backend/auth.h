#ifndef AUTH_H
#define AUTH_H

#include <string>
#include <map>
#include <ctime>
#include "data_manager.h"

namespace Auth {

struct SessionInfo {
    std::string token;
    std::string role; // "employee" or "admin"
    std::string userId; // e.g. "EMP001" or "admin"
    std::string usernameOrEmail;
    std::string name;
    time_t createdAt;
    time_t expiresAt;
};

// Password hashing
std::string sha256(const std::string& input);
std::string hashPassword(const std::string& password, const std::string& salt = "LeaveFlowSaaS2026Key");
bool verifyPassword(const std::string& password, const std::string& hashedPassword, const std::string& salt = "LeaveFlowSaaS2026Key");

// Session Management
std::string createSession(const std::string& role, const std::string& userId, const std::string& usernameOrEmail, const std::string& name);
bool validateSession(const std::string& token, SessionInfo& outSession);
void revokeSession(const std::string& token);
std::string extractBearerToken(const std::string& authHeader);

} // namespace Auth

#endif // AUTH_H
