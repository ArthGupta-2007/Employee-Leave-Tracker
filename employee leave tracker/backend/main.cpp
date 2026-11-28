#include <iostream>
#include <string>
#include <cstdlib>
#include "httplib.h"
#include "data_manager.h"
#include "routes.h"

#ifdef _WIN32
#include <direct.h>
#define MKDIR(d) _mkdir(d)
#else
#include <sys/stat.h>
#define MKDIR(d) mkdir(d, 0755)
#endif

using namespace leave_tracker;

int main(int argc, char* argv[]) {
    int port = 8000;
    if (argc > 1) {
        port = std::atoi(argv[1]);
        if (port <= 0 || port > 65535) port = 8000;
    }

    std::cout << "\n=================================================================\n";
    std::cout << "  EMPLOYEE LEAVE TRACKER - ENTERPRISE LEAVE MANAGEMENT SYSTEM\n";
    std::cout << "  High-Performance Pure C++ Backend + Plain Text File Database\n";
    std::cout << "=================================================================\n\n";

    // 1. Ensure data directory
    MKDIR("data");

    // 2. Initialize text-file storage engine
    std::cout << "[Storage] Initializing plain text file database in ./data/ ...\n";
    if (!DataManager::instance().init("data")) {
        std::cerr << "[Fatal Error] Could not initialize plain text storage engine.\n";
        return 1;
    }
    std::cout << "[Storage] Text files verified: employees.txt, leave_types.txt, leave_requests.txt, etc.\n";

    // 3. Set up HTTP Server
    httplib::Server svr;

    // Static Web Assets Mount Points
    svr.set_mount_point("/css", "frontend/css");
    svr.set_mount_point("/js", "frontend/js");
    svr.set_mount_point("/assets", "frontend/assets");
    svr.set_mount_point("/", "frontend");

    // Register all API routes
    Routes::registerRoutes(svr);

    std::cout << "\n[Server] Registered Endpoints:\n";
    std::cout << "  * Authentication: /api/login, /api/register, /api/admin/login, /api/logout\n";
    std::cout << "  * Employee:       /api/employee/dashboard, /api/employee/profile, /api/leave-types\n";
    std::cout << "  * Leave Actions:  /api/leaves/apply, /api/leaves/my, /api/leaves/cancel\n";
    std::cout << "  * Admin Suite:    /api/admin/dashboard, /api/admin/employees, /api/admin/leaves\n";
    std::cout << "                    /api/admin/leaves/status, /api/admin/leave-types, /api/admin/reports\n";
    std::cout << "  * Company Data:   /api/holidays, /api/departments, /api/notifications\n\n";

    std::cout << "[Ready] Web Application accessible at:\n";
    std::cout << "  -> Landing Page:        http://localhost:" << port << "/\n";
    std::cout << "  -> Login / Sign In:     http://localhost:" << port << "/login.html\n";
    std::cout << "  -> Employee Dashboard:  http://localhost:" << port << "/dashboard.html\n";
    std::cout << "  -> Apply for Leave:     http://localhost:" << port << "/apply-leave.html\n";
    std::cout << "  -> Leave History:       http://localhost:" << port << "/leave-history.html\n";
    std::cout << "  -> Calendar:            http://localhost:" << port << "/calendar.html\n";
    std::cout << "  -> Admin Dashboard:     http://localhost:" << port << "/admin-dashboard.html\n";
    std::cout << "  -> Admin Approvals:     http://localhost:" << port << "/approvals.html\n";
    std::cout << "  -> Admin Employees:     http://localhost:" << port << "/employees.html\n";
    std::cout << "  -> Reports & Analytics: http://localhost:" << port << "/reports.html\n\n";

    std::cout << "-----------------------------------------------------------------\n";
    std::cout << "Default Admin Credentials:    Username: admin                   Password: admin123\n";
    std::cout << "Default Employee Credentials: Email:    john.doe@company.com    Password: password123\n";
    std::cout << "-----------------------------------------------------------------\n";
    std::cout << "Press Ctrl+C in this console to terminate the server gracefully.\n\n";

    if (!svr.listen("0.0.0.0", port)) {
        std::cerr << "[Error] Failed to bind to port " << port << ".\n";
        return 1;
    }

    return 0;
}
