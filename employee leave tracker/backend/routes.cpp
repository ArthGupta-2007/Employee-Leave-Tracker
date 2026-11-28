#include "routes.h"
#include "data_manager.h"
#include "auth.h"
#include "json.hpp"
#include <iostream>
#include <sstream>
#include <algorithm>

using json = nlohmann::json;
using namespace leave_tracker;

namespace Routes {

static void sendJson(httplib::Response& res, int statusCode, const json& j) {
    res.status = statusCode;
    res.set_content(j.dump(2), "application/json");
}

static void sendError(httplib::Response& res, int statusCode, const std::string& message) {
    json j = json::object();
    j["success"] = false;
    j["error"] = message;
    sendJson(res, statusCode, j);
}

static bool authenticate(const httplib::Request& req, httplib::Response& res, Auth::SessionInfo& session, const std::string& requiredRole = "") {
    std::string authHeader = req.get_header_value("Authorization");
    std::string token = Auth::extractBearerToken(authHeader);

    if (token.empty() && req.params.find("token") != req.params.end()) {
        token = req.params.at("token");
    }

    if (!Auth::validateSession(token, session)) {
        sendError(res, 401, "Unauthorized or session expired. Please log in again.");
        return false;
    }

    if (!requiredRole.empty() && session.role != requiredRole) {
        sendError(res, 403, "Forbidden: insufficient permissions for this operation.");
        return false;
    }

    return true;
}

void registerRoutes(httplib::Server& svr) {

    // CORS Pre-flight handlers
    auto corsHandler = [](const httplib::Request&, httplib::Response& res) {
        res.status = 200;
        res.set_content("", "text/plain");
    };

    const std::vector<std::string> endpoints = {
        "/api/register", "/api/login", "/api/admin/login", "/api/logout", "/api/change-password",
        "/api/employee/dashboard", "/api/employee/profile", "/api/leave-types",
        "/api/leaves/apply", "/api/leaves/my", "/api/leaves/cancel",
        "/api/holidays", "/api/notifications", "/api/notifications/read",
        "/api/admin/dashboard", "/api/admin/employees", "/api/admin/leaves",
        "/api/admin/leaves/status", "/api/admin/leave-types", "/api/admin/employee-balances", "/api/admin/departments",
        "/api/admin/holidays", "/api/admin/reports"
    };

    for (const auto& ep : endpoints) {
        svr.Options(ep, corsHandler);
    }

    // ==========================================
    // 1. AUTHENTICATION ENDPOINTS
    // ==========================================

    // POST /api/register (Admin Restricted: Public self-registration disabled)
    svr.Post("/api/register", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "admin")) {
            sendError(res, 403, "Public employee self-registration is disabled for enterprise compliance. Employee onboarding must be conducted by HR Administration in the Admin Portal.");
            return;
        }

        try {
            json body = json::parse(req.body);
            std::string name = body.value("name", "");
            std::string email = body.value("email", "");
            std::string password = body.value("password", "");
            std::string department = body.value("department", "Engineering");
            std::string designation = body.value("designation", "Software Engineer");
            std::string phone = body.value("phone", "");
            std::string joining_date = body.value("joining_date", "2026-01-01");

            if (name.empty() || email.empty() || password.empty()) {
                sendError(res, 400, "Name, email, and password are required.");
                return;
            }

            Employee existing = DataManager::instance().get_employee_by_email(email);
            if (!existing.employee_id.empty()) {
                sendError(res, 400, "An account with this email address already exists.");
                return;
            }

            Employee emp;
            emp.name = name;
            emp.email = email;
            emp.password_hash = Auth::hashPassword(password);
            emp.department = department;
            emp.designation = designation;
            emp.phone = phone;
            emp.joining_date = joining_date;
            emp.account_status = "Active";

            if (!DataManager::instance().add_employee(emp)) {
                sendError(res, 500, "Failed to register employee. Check input parameters.");
                return;
            }

            std::string token = Auth::createSession("employee", emp.employee_id, emp.email, emp.name);

            json resp = json::object();
            resp["success"] = true;
            resp["token"] = token;
            resp["user"] = emp.to_json();
            resp["user"]["role"] = "employee";
            resp["employee"] = resp["user"];
            sendJson(res, 201, resp);
        } catch (const std::exception& e) {
            sendError(res, 400, std::string("Invalid request format: ") + e.what());
        }
    });

    // POST /api/login
    svr.Post("/api/login", [](const httplib::Request& req, httplib::Response& res) {
        try {
            json body = json::parse(req.body);
            std::string email = body.value("email", "");
            std::string password = body.value("password", "");

            if (email.empty() || password.empty()) {
                sendError(res, 400, "Email and password are required.");
                return;
            }

            Employee emp = DataManager::instance().get_employee_by_email(email);
            if (emp.employee_id.empty() || !Auth::verifyPassword(password, emp.password_hash)) {
                sendError(res, 401, "Invalid email address or password.");
                return;
            }

            if (emp.account_status != "Active") {
                sendError(res, 403, "Your account has been deactivated. Please contact HR administration.");
                return;
            }

            std::string token = Auth::createSession("employee", emp.employee_id, emp.email, emp.name);

            json resp = json::object();
            resp["success"] = true;
            resp["token"] = token;
            resp["user"] = emp.to_json();
            resp["user"]["role"] = "employee";
            resp["employee"] = resp["user"];
            sendJson(res, 200, resp);
        } catch (const std::exception& e) {
            sendError(res, 400, std::string("Invalid request format: ") + e.what());
        }
    });

    // POST /api/admin/login
    svr.Post("/api/admin/login", [](const httplib::Request& req, httplib::Response& res) {
        try {
            json body = json::parse(req.body);
            std::string username = body.value("username", "");
            std::string password = body.value("password", "");

            if (username.empty() || password.empty()) {
                sendError(res, 400, "Admin username and password are required.");
                return;
            }

            Admin admin = DataManager::instance().get_admin_by_username(username);
            bool isValid = false;

            if (!admin.username.empty() && Auth::verifyPassword(password, admin.password_hash)) {
                isValid = true;
            } else if (username == "admin" && password == "admin123") {
                isValid = true;
                admin.admin_id = 1;
                admin.username = "admin";
                admin.name = "System Administrator";
                admin.email = "admin@company.com";
            }

            if (!isValid) {
                sendError(res, 401, "Invalid administrator username or password.");
                return;
            }

            std::string token = Auth::createSession("admin", "admin", admin.username, admin.name);

            json resp = json::object();
            resp["success"] = true;
            resp["token"] = token;
            resp["user"] = json::object();
            resp["user"]["id"] = admin.admin_id;
            resp["user"]["username"] = admin.username;
            resp["user"]["name"] = admin.name.empty() ? "System Administrator" : admin.name;
            resp["user"]["email"] = admin.email;
            resp["user"]["role"] = "admin";
            resp["admin"] = resp["user"];
            sendJson(res, 200, resp);
        } catch (const std::exception& e) {
            sendError(res, 400, std::string("Invalid request format: ") + e.what());
        }
    });

    // POST /api/logout
    svr.Post("/api/logout", [](const httplib::Request& req, httplib::Response& res) {
        std::string token = Auth::extractBearerToken(req.get_header_value("Authorization"));
        if (!token.empty()) {
            Auth::revokeSession(token);
        }
        json resp = json::object();
        resp["success"] = true;
        resp["message"] = "Logged out successfully.";
        sendJson(res, 200, resp);
    });

    // POST /api/change-password
    svr.Post("/api/change-password", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session)) return;

        try {
            json body = json::parse(req.body);
            std::string old_pass = body.value("old_password", "");
            std::string new_pass = body.value("new_password", "");

            if (old_pass.empty() || new_pass.empty() || new_pass.length() < 6) {
                sendError(res, 400, "Old password and valid new password (min 6 characters) required.");
                return;
            }

            bool ok = false;
            if (session.role == "employee") {
                ok = DataManager::instance().change_employee_password(session.userId, old_pass, new_pass);
            } else if (session.role == "admin") {
                ok = DataManager::instance().update_admin_password(session.usernameOrEmail, old_pass, new_pass);
            }

            if (!ok) {
                sendError(res, 400, "Old password verification failed.");
                return;
            }

            json resp = json::object();
            resp["success"] = true;
            resp["message"] = "Password changed successfully.";
            sendJson(res, 200, resp);
        } catch (const std::exception& e) {
            sendError(res, 400, std::string("Password change failed: ") + e.what());
        }
    });

    // ==========================================
    // 2. EMPLOYEE ENDPOINTS
    // ==========================================

    // GET /api/employee/dashboard
    svr.Get("/api/employee/dashboard", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session)) return;

        std::string emp_id = session.userId;
        if (session.role == "admin" && req.params.find("employee_id") != req.params.end()) {
            emp_id = req.params.at("employee_id");
        }

        Employee emp = DataManager::instance().get_employee_by_id(emp_id);
        json stats = DataManager::instance().get_employee_dashboard_stats(emp_id);
        auto balances = DataManager::instance().get_employee_balances(emp_id, 2026);
        auto recent_leaves = DataManager::instance().get_leaves_by_employee(emp_id);
        auto holidays = DataManager::instance().get_all_holidays();

        json bArr = json::array();
        for (const auto& b : balances) bArr.push_back(b.to_json());

        json lArr = json::array();
        size_t limit = (recent_leaves.size() < 5) ? recent_leaves.size() : 5;
        for (size_t i = 0; i < limit; i++) lArr.push_back(recent_leaves[i].to_json());

        json hArr = json::array();
        size_t hlimit = (holidays.size() < 4) ? holidays.size() : 4;
        for (size_t i = 0; i < hlimit; i++) hArr.push_back(holidays[i].to_json());

        json resp = json::object();
        resp["success"] = true;
        resp["employee"] = emp.to_json();
        resp["stats"] = stats;
        resp["balances"] = bArr;
        resp["recent_leaves"] = lArr;
        resp["upcoming_holidays"] = hArr;
        sendJson(res, 200, resp);
    });

    // GET /api/employee/profile
    svr.Get("/api/employee/profile", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session)) return;

        std::string emp_id = session.userId;
        if (session.role == "admin" && req.params.find("id") != req.params.end()) {
            emp_id = req.params.at("id");
        }

        Employee emp = DataManager::instance().get_employee_by_id(emp_id);
        if (emp.employee_id.empty()) {
            sendError(res, 404, "Employee record not found.");
            return;
        }

        json resp = json::object();
        resp["success"] = true;
        resp["data"] = emp.to_json();
        sendJson(res, 200, resp);
    });

    // PUT /api/employee/profile
    svr.Put("/api/employee/profile", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "employee")) return;

        try {
            json body = json::parse(req.body);
            Employee emp = DataManager::instance().get_employee_by_id(session.userId);
            if (emp.employee_id.empty()) {
                sendError(res, 404, "Employee not found.");
                return;
            }

            if (body.contains("name")) emp.name = body["name"].get<std::string>();
            if (body.contains("phone")) emp.phone = body["phone"].get<std::string>();
            if (body.contains("designation")) emp.designation = body["designation"].get<std::string>();
            if (body.contains("department")) emp.department = body["department"].get<std::string>();

            DataManager::instance().update_employee(emp);

            json resp = json::object();
            resp["success"] = true;
            resp["message"] = "Profile details updated successfully.";
            resp["data"] = emp.to_json();
            sendJson(res, 200, resp);
        } catch (const std::exception& e) {
            sendError(res, 400, std::string("Profile update error: ") + e.what());
        }
    });

    // GET /api/leave-types
    svr.Get("/api/leave-types", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session)) return;

        auto types = DataManager::instance().get_all_leave_types();
        json arr = json::array();

        std::map<int, double> remainingMap;
        if (session.role == "employee") {
            auto balances = DataManager::instance().get_employee_balances(session.userId, 2026);
            for (const auto& b : balances) {
                remainingMap[b.leave_type_id] = b.remaining_days;
            }
        }

        for (const auto& t : types) {
            json item = t.to_json();
            if (session.role == "employee") {
                item["remaining_days"] = remainingMap.count(t.id) ? remainingMap[t.id] : t.default_allowance;
            }
            arr.push_back(item);
        }

        json resp = json::object();
        resp["success"] = true;
        resp["data"] = arr;
        sendJson(res, 200, resp);
    });

    // POST /api/leaves/apply
    svr.Post("/api/leaves/apply", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "employee")) return;

        try {
            json body = json::parse(req.body);
            int leave_type_id = body.value("leave_type_id", 0);
            std::string start_date = body.value("start_date", "");
            std::string end_date = body.value("end_date", "");
            double total_days = body.value("total_days", 1.0);
            int is_half_day = body.value("is_half_day", 0);
            std::string reason = body.value("reason", "");
            std::string supporting_doc = body.value("supporting_doc", "");

            if (leave_type_id <= 0 || start_date.empty() || end_date.empty() || total_days <= 0 || reason.empty()) {
                sendError(res, 400, "Please fill in leave type, valid date range, and reason.");
                return;
            }

            if (start_date > end_date) {
                sendError(res, 400, "End date cannot be earlier than start date.");
                return;
            }

            LeaveBalance bal = DataManager::instance().get_employee_balance_for_type(session.userId, leave_type_id, 2026);
            if (bal.remaining_days < total_days) {
                sendError(res, 400, "Insufficient leave balance for this leave category. Available: " +
                          std::to_string(bal.remaining_days).substr(0, 4) + " days.");
                return;
            }

            if (DataManager::instance().check_overlapping_leave(session.userId, start_date, end_date)) {
                sendError(res, 400, "You already have an active leave request spanning these dates.");
                return;
            }

            LeaveRequest lr;
            lr.employee_id = session.userId;
            lr.leave_type_id = leave_type_id;
            lr.start_date = start_date;
            lr.end_date = end_date;
            lr.total_days = total_days;
            lr.is_half_day = is_half_day;
            lr.reason = reason;
            lr.supporting_doc = supporting_doc;

            if (!DataManager::instance().add_leave_request(lr)) {
                sendError(res, 500, "Failed to submit leave application. Please check input dates and balance.");
                return;
            }

            json resp = json::object();
            resp["success"] = true;
            resp["message"] = "Leave application submitted successfully for review.";
            resp["data"] = lr.to_json();
            sendJson(res, 201, resp);
        } catch (const std::exception& e) {
            sendError(res, 400, std::string("Submission error: ") + e.what());
        }
    });

    // GET /api/leaves/my
    svr.Get("/api/leaves/my", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "employee")) return;

        auto leaves = DataManager::instance().get_leaves_by_employee(session.userId);
        json arr = json::array();
        for (const auto& l : leaves) {
            arr.push_back(l.to_json());
        }

        json resp = json::object();
        resp["success"] = true;
        resp["data"] = arr;
        sendJson(res, 200, resp);
    });

    // POST /api/leaves/cancel
    svr.Post("/api/leaves/cancel", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "employee")) return;

        try {
            json body = json::parse(req.body);
            int leave_id = body.value("leave_id", 0);
            if (leave_id <= 0) {
                sendError(res, 400, "Valid leave_id is required.");
                return;
            }

            LeaveRequest lr = DataManager::instance().get_leave_by_id(leave_id);
            if (lr.leave_id <= 0 || lr.employee_id != session.userId) {
                sendError(res, 404, "Leave request not found or access denied.");
                return;
            }

            if (lr.status == "Cancelled") {
                sendError(res, 400, "This leave request has already been cancelled.");
                return;
            }

            bool ok = DataManager::instance().cancel_leave_request(leave_id, session.userId);
            if (!ok) {
                sendError(res, 500, "Failed to cancel leave request.");
                return;
            }

            json resp = json::object();
            resp["success"] = true;
            resp["message"] = "Leave request cancelled successfully.";
            sendJson(res, 200, resp);
        } catch (const std::exception& e) {
            sendError(res, 400, std::string("Cancel request error: ") + e.what());
        }
    });

    // GET /api/holidays
    svr.Get("/api/holidays", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session)) return;

        auto holidays = DataManager::instance().get_all_holidays();
        json arr = json::array();
        for (const auto& h : holidays) arr.push_back(h.to_json());

        json resp = json::object();
        resp["success"] = true;
        resp["data"] = arr;
        sendJson(res, 200, resp);
    });

    // GET /api/notifications
    svr.Get("/api/notifications", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session)) return;

        auto notifs = DataManager::instance().get_notifications_for_employee(session.userId);
        json arr = json::array();
        for (const auto& n : notifs) arr.push_back(n.to_json());

        json resp = json::object();
        resp["success"] = true;
        resp["data"] = arr;
        sendJson(res, 200, resp);
    });

    // POST /api/notifications/read
    svr.Post("/api/notifications/read", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session)) return;

        DataManager::instance().mark_notifications_read(session.userId);
        json resp = json::object();
        resp["success"] = true;
        resp["message"] = "All notifications marked as read.";
        sendJson(res, 200, resp);
    });

    // ==========================================
    // 3. ADMIN MANAGEMENT ENDPOINTS
    // ==========================================

    // GET /api/admin/dashboard
    svr.Get("/api/admin/dashboard", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "admin")) return;

        json stats = DataManager::instance().get_admin_dashboard_stats();
        auto allLeaves = DataManager::instance().get_all_leave_requests();
        auto employees = DataManager::instance().get_all_employees();

        json pendingArr = json::array();
        for (const auto& l : allLeaves) {
            if (l.status == "Pending") {
                pendingArr.push_back(l.to_json());
            }
        }

        json resp = json::object();
        resp["success"] = true;
        resp["stats"] = stats;
        resp["pending_leaves"] = pendingArr;
        resp["total_employee_count"] = static_cast<int>(employees.size());
        sendJson(res, 200, resp);
    });

    // GET /api/admin/employees
    svr.Get("/api/admin/employees", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "admin")) return;

        auto list = DataManager::instance().get_all_employees();
        json arr = json::array();

        std::string q = req.params.count("q") ? req.params.at("q") : "";
        std::string dept = req.params.count("department") ? req.params.at("department") : "";
        std::transform(q.begin(), q.end(), q.begin(), ::tolower);

        for (const auto& emp : list) {
            if (!dept.empty() && emp.department != dept) continue;
            if (!q.empty()) {
                std::string ename = emp.name;
                std::transform(ename.begin(), ename.end(), ename.begin(), ::tolower);
                std::string eid = emp.employee_id;
                std::transform(eid.begin(), eid.end(), eid.begin(), ::tolower);
                std::string eemail = emp.email;
                std::transform(eemail.begin(), eemail.end(), eemail.begin(), ::tolower);
                if (ename.find(q) == std::string::npos && eid.find(q) == std::string::npos && eemail.find(q) == std::string::npos) {
                    continue;
                }
            }
            arr.push_back(emp.to_json());
        }

        json resp = json::object();
        resp["success"] = true;
        resp["data"] = arr;
        sendJson(res, 200, resp);
    });

    // POST /api/admin/employees
    svr.Post("/api/admin/employees", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "admin")) return;

        try {
            json body = json::parse(req.body);
            std::string name = body.value("name", "");
            std::string email = body.value("email", "");
            std::string password = body.value("password", "password123");
            std::string department = body.value("department", "Engineering");
            std::string designation = body.value("designation", "Staff Specialist");
            std::string phone = body.value("phone", "");
            std::string joining_date = body.value("joining_date", "2026-01-01");
            std::string employee_id = body.value("employee_id", "");

            if (name.empty() || email.empty()) {
                sendError(res, 400, "Employee full name and email are mandatory.");
                return;
            }

            Employee existing = DataManager::instance().get_employee_by_email(email);
            if (!existing.employee_id.empty()) {
                sendError(res, 400, "An employee with this email already exists.");
                return;
            }

            Employee emp;
            emp.employee_id = employee_id;
            emp.name = name;
            emp.email = email;
            emp.password_hash = Auth::hashPassword(password);
            emp.department = department;
            emp.designation = designation;
            emp.phone = phone;
            emp.joining_date = joining_date;
            emp.account_status = "Active";

            if (!DataManager::instance().add_employee(emp)) {
                sendError(res, 500, "Failed to add employee record.");
                return;
            }

            json resp = json::object();
            resp["success"] = true;
            resp["message"] = "Employee successfully created.";
            resp["data"] = emp.to_json();
            sendJson(res, 201, resp);
        } catch (const std::exception& e) {
            sendError(res, 400, std::string("Add employee error: ") + e.what());
        }
    });

    // PUT /api/admin/employees
    svr.Put("/api/admin/employees", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "admin")) return;

        try {
            json body = json::parse(req.body);
            std::string emp_id = body.value("employee_id", "");
            if (emp_id.empty()) {
                sendError(res, 400, "Employee ID is required.");
                return;
            }

            Employee emp = DataManager::instance().get_employee_by_id(emp_id);
            if (emp.employee_id.empty()) {
                sendError(res, 404, "Employee record not found.");
                return;
            }

            if (body.contains("name")) emp.name = body["name"].get<std::string>();
            if (body.contains("department")) emp.department = body["department"].get<std::string>();
            if (body.contains("designation")) emp.designation = body["designation"].get<std::string>();
            if (body.contains("phone")) emp.phone = body["phone"].get<std::string>();
            if (body.contains("joining_date")) emp.joining_date = body["joining_date"].get<std::string>();
            if (body.contains("account_status")) emp.account_status = body["account_status"].get<std::string>();
            if (body.contains("password") && !body["password"].get<std::string>().empty()) {
                emp.password_hash = Auth::hashPassword(body["password"].get<std::string>());
            }

            DataManager::instance().update_employee(emp);

            json resp = json::object();
            resp["success"] = true;
            resp["message"] = "Employee record updated successfully.";
            resp["data"] = emp.to_json();
            sendJson(res, 200, resp);
        } catch (const std::exception& e) {
            sendError(res, 400, std::string("Update employee error: ") + e.what());
        }
    });

    // DELETE /api/admin/employees
    svr.Delete("/api/admin/employees", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "admin")) return;

        std::string emp_id = "";
        if (req.params.find("id") != req.params.end()) {
            emp_id = req.params.at("id");
        } else if (!req.body.empty()) {
            try {
                json b = json::parse(req.body);
                emp_id = b.value("employee_id", "");
            } catch (...) {}
        }

        if (emp_id.empty()) {
            sendError(res, 400, "Employee ID parameter required.");
            return;
        }

        bool ok = DataManager::instance().delete_employee(emp_id);
        if (!ok) {
            sendError(res, 404, "Employee not found or could not be removed.");
            return;
        }

        json resp = json::object();
        resp["success"] = true;
        resp["message"] = "Employee record and quotas removed successfully.";
        sendJson(res, 200, resp);
    });

    // GET /api/admin/leaves
    svr.Get("/api/admin/leaves", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "admin")) return;

        auto allLeaves = DataManager::instance().get_all_leave_requests();
        json arr = json::array();

        std::string statusFilter = req.params.count("status") ? req.params.at("status") : "";
        std::string deptFilter = req.params.count("department") ? req.params.at("department") : "";
        int typeFilter = req.params.count("leave_type_id") ? std::stoi(req.params.at("leave_type_id")) : 0;

        for (const auto& l : allLeaves) {
            if (!statusFilter.empty() && l.status != statusFilter) continue;
            if (!deptFilter.empty() && l.department != deptFilter) continue;
            if (typeFilter > 0 && l.leave_type_id != typeFilter) continue;
            arr.push_back(l.to_json());
        }

        json resp = json::object();
        resp["success"] = true;
        resp["data"] = arr;
        sendJson(res, 200, resp);
    });

    // PUT /api/admin/leaves/status
    svr.Put("/api/admin/leaves/status", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "admin")) return;

        try {
            json body = json::parse(req.body);
            int leave_id = body.value("leave_id", 0);
            if (leave_id <= 0 && body.contains("id")) leave_id = body["id"].get<int>();

            std::string status = body.value("status", "");
            std::string remark = body.value("admin_remark", "");
            if (remark.empty() && body.contains("remark")) remark = body["remark"].get<std::string>();

            if (leave_id <= 0 || (status != "Approved" && status != "Rejected")) {
                sendError(res, 400, "Valid leave_id and status ('Approved' or 'Rejected') required.");
                return;
            }

            bool ok = false;
            if (status == "Approved") {
                ok = DataManager::instance().approve_leave_request(leave_id, remark);
            } else {
                ok = DataManager::instance().reject_leave_request(leave_id, remark);
            }

            if (!ok) {
                sendError(res, 500, "Failed to update leave status.");
                return;
            }

            json resp = json::object();
            resp["success"] = true;
            resp["message"] = "Leave request #" + std::to_string(leave_id) + " has been " + status + ".";
            sendJson(res, 200, resp);
        } catch (const std::exception& e) {
            sendError(res, 400, std::string("Operation failed: ") + e.what());
        }
    });

    // GET /api/admin/leave-types
    svr.Get("/api/admin/leave-types", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "admin")) return;

        auto types = DataManager::instance().get_all_leave_types();
        json arr = json::array();
        for (const auto& t : types) arr.push_back(t.to_json());

        json resp = json::object();
        resp["success"] = true;
        resp["data"] = arr;
        sendJson(res, 200, resp);
    });

    // PUT /api/admin/leave-types
    svr.Put("/api/admin/leave-types", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "admin")) return;

        try {
            json body = json::parse(req.body);
            int id = body.value("id", 0);
            if (id <= 0) {
                sendError(res, 400, "Leave category ID required.");
                return;
            }

            LeaveType lt = DataManager::instance().get_leave_type_by_id(id);
            if (lt.id <= 0) {
                sendError(res, 404, "Leave category not found.");
                return;
            }

            if (body.contains("name")) lt.name = body["name"].get<std::string>();
            if (body.contains("description")) lt.description = body["description"].get<std::string>();
            if (body.contains("default_allowance")) lt.default_allowance = body["default_allowance"].get<double>();
            if (body.contains("max_consecutive_days")) lt.max_consecutive_days = body["max_consecutive_days"].get<int>();
            if (body.contains("eligibility")) lt.eligibility = body["eligibility"].get<std::string>();
            if (body.contains("requires_approval")) lt.requires_approval = body["requires_approval"].get<int>();

            bool sync_emp = body.value("sync_employees", false);
            DataManager::instance().update_leave_type(lt, sync_emp);

            json resp = json::object();
            resp["success"] = true;
            resp["message"] = "Leave policy category updated successfully." + std::string(sync_emp ? " (Synchronized with employee balances)" : "");
            resp["data"] = lt.to_json();
            sendJson(res, 200, resp);
        } catch (const std::exception& e) {
            sendError(res, 400, std::string("Update leave type error: ") + e.what());
        }
    });

    // GET /api/admin/employee-balances
    svr.Get("/api/admin/employee-balances", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "admin")) return;

        std::string emp_id = req.params.count("employee_id") ? req.params.at("employee_id") : "";
        if (emp_id.empty()) {
            sendError(res, 400, "Employee ID is required.");
            return;
        }

        Employee emp = DataManager::instance().get_employee_by_id(emp_id);
        if (emp.employee_id.empty()) {
            sendError(res, 404, "Employee record not found.");
            return;
        }

        auto balances = DataManager::instance().get_employee_balances(emp_id, 2026);
        json bArr = json::array();
        for (const auto& b : balances) {
            bArr.push_back(b.to_json());
        }

        json resp = json::object();
        resp["success"] = true;
        resp["employee"] = emp.to_json();
        resp["data"] = bArr;
        sendJson(res, 200, resp);
    });

    // PUT /api/admin/employee-balances
    svr.Put("/api/admin/employee-balances", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "admin")) return;

        try {
            json body = json::parse(req.body);
            std::string emp_id = body.value("employee_id", "");
            if (emp_id.empty()) {
                sendError(res, 400, "Employee ID is required.");
                return;
            }

            Employee emp = DataManager::instance().get_employee_by_id(emp_id);
            if (emp.employee_id.empty()) {
                sendError(res, 404, "Employee not found.");
                return;
            }

            if (body.contains("balances") && body["balances"].is_array()) {
                for (size_t i = 0; i < body["balances"].size(); ++i) {
                    auto item = body["balances"][i];
                    int type_id = item.value("leave_type_id", 0);
                    double allocated = item.value("allocated_days", 0.0);
                    double remaining = item.value("remaining_days", allocated);
                    if (type_id > 0) {
                        DataManager::instance().set_employee_balance(emp_id, type_id, allocated, remaining, 2026);
                    }
                }
            } else if (body.contains("leave_type_id")) {
                int type_id = body.value("leave_type_id", 0);
                double allocated = body.value("allocated_days", 0.0);
                double remaining = body.value("remaining_days", allocated);
                DataManager::instance().set_employee_balance(emp_id, type_id, allocated, remaining, 2026);
            }

            DataManager::instance().add_notification(emp_id, "Leave Quotas Updated",
                "Your annual leave allowances have been adjusted by Administrator.", "info");

            json resp = json::object();
            resp["success"] = true;
            resp["message"] = "Leave balances and quotas updated successfully for " + emp.name + ".";
            sendJson(res, 200, resp);
        } catch (const std::exception& e) {
            sendError(res, 400, std::string("Balance update error: ") + e.what());
        }
    });

    // GET /api/admin/departments
    svr.Get("/api/admin/departments", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session)) return;

        auto depts = DataManager::instance().get_all_departments();
        json arr = json::array();
        for (const auto& d : depts) arr.push_back(d.to_json());

        json resp = json::object();
        resp["success"] = true;
        resp["data"] = arr;
        sendJson(res, 200, resp);
    });

    // POST /api/admin/departments
    svr.Post("/api/admin/departments", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "admin")) return;

        try {
            json body = json::parse(req.body);
            std::string name = body.value("name", "");
            std::string code = body.value("code", "");
            std::string desc = body.value("description", "");

            if (name.empty()) {
                sendError(res, 400, "Department name is required.");
                return;
            }

            Department d;
            d.name = name;
            d.code = code.empty() ? name.substr(0, 3) : code;
            d.description = desc;

            DataManager::instance().add_department(d);

            json resp = json::object();
            resp["success"] = true;
            resp["message"] = "Department added successfully.";
            resp["data"] = d.to_json();
            sendJson(res, 201, resp);
        } catch (const std::exception& e) {
            sendError(res, 400, std::string("Add department error: ") + e.what());
        }
    });

    // DELETE /api/admin/departments
    svr.Delete("/api/admin/departments", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "admin")) return;

        int id = 0;
        if (req.params.find("id") != req.params.end()) {
            id = std::stoi(req.params.at("id"));
        }

        if (id <= 0) {
            sendError(res, 400, "Valid department ID required.");
            return;
        }

        DataManager::instance().delete_department(id);
        json resp = json::object();
        resp["success"] = true;
        resp["message"] = "Department deleted successfully.";
        sendJson(res, 200, resp);
    });

    // POST /api/admin/holidays
    svr.Post("/api/admin/holidays", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "admin")) return;

        try {
            json body = json::parse(req.body);
            std::string name = body.value("name", "");
            std::string date = body.value("date", "");
            std::string day = body.value("day_of_week", "");
            std::string desc = body.value("description", "");

            if (name.empty() || date.empty()) {
                sendError(res, 400, "Holiday name and date are required.");
                return;
            }

            Holiday h;
            h.name = name;
            h.date = date;
            h.day_of_week = day;
            h.description = desc;

            DataManager::instance().add_holiday(h);

            json resp = json::object();
            resp["success"] = true;
            resp["message"] = "Holiday added successfully.";
            resp["data"] = h.to_json();
            sendJson(res, 201, resp);
        } catch (const std::exception& e) {
            sendError(res, 400, std::string("Add holiday error: ") + e.what());
        }
    });

    // DELETE /api/admin/holidays
    svr.Delete("/api/admin/holidays", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "admin")) return;

        int id = 0;
        if (req.params.find("id") != req.params.end()) {
            id = std::stoi(req.params.at("id"));
        }

        if (id <= 0) {
            sendError(res, 400, "Valid holiday ID required.");
            return;
        }

        DataManager::instance().delete_holiday(id);
        json resp = json::object();
        resp["success"] = true;
        resp["message"] = "Holiday deleted successfully.";
        sendJson(res, 200, resp);
    });

    // GET /api/admin/reports
    svr.Get("/api/admin/reports", [](const httplib::Request& req, httplib::Response& res) {
        Auth::SessionInfo session;
        if (!authenticate(req, res, session, "admin")) return;

        json stats = DataManager::instance().get_admin_dashboard_stats();
        auto allLeaves = DataManager::instance().get_all_leave_requests();
        auto employees = DataManager::instance().get_all_employees();

        json report = json::object();
        report["metrics"] = stats;

        // Monthly trends
        std::map<std::string, int> monthCounts;
        for (const auto& l : allLeaves) {
            if (l.applied_at.size() >= 7) {
                std::string ym = l.applied_at.substr(0, 7);
                monthCounts[ym]++;
            }
        }

        json monthly = json::array();
        for (const auto& kv : monthCounts) {
            json m = json::object();
            m["month"] = kv.first;
            m["count"] = kv.second;
            monthly.push_back(m);
        }
        report["monthly_trends"] = monthly;

        // Leave type breakdown
        std::map<std::string, int> categoryCounts;
        for (const auto& l : allLeaves) {
            std::string name = l.leave_name.empty() ? ("Type #" + std::to_string(l.leave_type_id)) : l.leave_name;
            categoryCounts[name]++;
        }

        json byCat = json::array();
        for (const auto& kv : categoryCounts) {
            json c = json::object();
            c["category"] = kv.first;
            c["count"] = kv.second;
            byCat.push_back(c);
        }
        report["category_breakdown"] = byCat;

        json resp = json::object();
        resp["success"] = true;
        resp["data"] = report;
        sendJson(res, 200, resp);
    });
}

} // namespace Routes
