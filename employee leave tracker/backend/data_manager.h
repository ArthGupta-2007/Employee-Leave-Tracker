#ifndef DATA_MANAGER_H
#define DATA_MANAGER_H

#include <string>
#include <vector>
#include <map>
#include "json.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace leave_tracker {

class AppMutex {
#ifdef _WIN32
    CRITICAL_SECTION cs_;
public:
    AppMutex() { InitializeCriticalSection(&cs_); }
    ~AppMutex() { DeleteCriticalSection(&cs_); }
    void lock() { EnterCriticalSection(&cs_); }
    void unlock() { LeaveCriticalSection(&cs_); }
#else
public:
    void lock() {}
    void unlock() {}
#endif
};

template<typename M>
class AppLockGuard {
    M& m_;
public:
    explicit AppLockGuard(M& m) : m_(m) { m_.lock(); }
    ~AppLockGuard() { m_.unlock(); }
};

struct Employee {
    std::string employee_id; // e.g. "EMP001"
    std::string name;
    std::string email;
    std::string password_hash;
    std::string department;
    std::string designation;
    std::string phone;
    std::string joining_date;
    std::string account_status; // "Active", "Inactive"

    nlohmann::json to_json(bool include_hash = false) const;
};

struct Admin {
    int admin_id = 1;
    std::string username;
    std::string password_hash;
    std::string name;
    std::string email;

    nlohmann::json to_json() const;
};

struct LeaveType {
    int id = 0;
    std::string code;
    std::string name;
    std::string description;
    double default_allowance = 0;
    int max_consecutive_days = 0;
    std::string eligibility = "All";
    int requires_approval = 1;

    nlohmann::json to_json() const;
};

struct LeaveRequest {
    int leave_id = 0;
    std::string employee_id;
    int leave_type_id = 0;
    std::string start_date;
    std::string end_date;
    double total_days = 1.0;
    int is_half_day = 0; // 0 = Full Day, 1 = Half Day
    std::string reason;
    std::string supporting_doc;
    std::string status = "Pending"; // "Pending", "Approved", "Rejected", "Cancelled"
    std::string admin_remark;
    std::string applied_at;
    std::string decision_at;

    // Enriched display properties
    std::string employee_name;
    std::string department;
    std::string leave_name;
    std::string leave_code;

    nlohmann::json to_json() const;
};

struct LeaveBalance {
    int balance_id = 0;
    std::string employee_id;
    int leave_type_id = 0;
    double allocated_days = 0;
    double used_days = 0;
    double remaining_days = 0;
    int year = 2026;

    // Enriched
    std::string leave_name;
    std::string leave_code;

    nlohmann::json to_json() const;
};

struct Holiday {
    int holiday_id = 0;
    std::string name;
    std::string date;
    std::string day_of_week;
    std::string description;

    nlohmann::json to_json() const;
};

struct Department {
    int department_id = 0;
    std::string name;
    std::string code;
    std::string description;

    nlohmann::json to_json() const;
};

struct Notification {
    int notification_id = 0;
    std::string employee_id; // "ALL" or specific employee ID
    std::string title;
    std::string message;
    std::string type = "info"; // "info", "success", "warning", "danger"
    std::string created_at;
    int is_read = 0;

    nlohmann::json to_json() const;
};

class DataManager {
private:
    std::string data_dir_ = "data";
    AppMutex mutex_;

    std::vector<Employee> employees_;
    std::vector<Admin> admins_;
    std::vector<LeaveType> leave_types_;
    std::vector<LeaveRequest> leave_requests_;
    std::vector<LeaveBalance> leave_balances_;
    std::vector<Holiday> holidays_;
    std::vector<Department> departments_;
    std::vector<Notification> notifications_;

    int next_leave_id_ = 1001;
    int next_balance_id_ = 1;
    int next_holiday_id_ = 1;
    int next_department_id_ = 1;
    int next_notification_id_ = 1;

public:
    static DataManager& instance() {
        static DataManager inst;
        return inst;
    }

    bool init(const std::string& data_dir = "data");

    // File I/O operations for plain .txt files
    void load_all_files();
    void save_employees();
    void save_admins();
    void save_leave_types();
    void save_leave_requests();
    void save_leave_balances();
    void save_holidays();
    void save_departments();
    void save_notifications();

    // Helper text escaping
    static std::string escape_text(const std::string& str);
    static std::string unescape_text(const std::string& str);
    static std::vector<std::string> split(const std::string& str, char delimiter);

    // Employees CRUD
    std::vector<Employee> get_all_employees();
    Employee get_employee_by_id(const std::string& emp_id);
    Employee get_employee_by_email(const std::string& email);
    bool add_employee(Employee& emp);
    bool update_employee(const Employee& emp);
    bool delete_employee(const std::string& emp_id);
    bool change_employee_password(const std::string& emp_id, const std::string& old_pass, const std::string& new_pass);

    // Admins
    Admin get_admin_by_username(const std::string& username);
    bool update_admin_password(const std::string& username, const std::string& old_pass, const std::string& new_pass);

    // Leave Types
    std::vector<LeaveType> get_all_leave_types();
    LeaveType get_leave_type_by_id(int id);
    bool update_leave_type(const LeaveType& lt, bool sync_existing_employees = false);

    // Leave Requests & Approvals
    std::vector<LeaveRequest> get_all_leave_requests();
    std::vector<LeaveRequest> get_leaves_by_employee(const std::string& emp_id);
    LeaveRequest get_leave_by_id(int leave_id);
    bool check_overlapping_leave(const std::string& emp_id, const std::string& start, const std::string& end);
    bool add_leave_request(LeaveRequest& req);
    bool approve_leave_request(int leave_id, const std::string& admin_remark);
    bool reject_leave_request(int leave_id, const std::string& admin_remark);
    bool cancel_leave_request(int leave_id, const std::string& emp_id);

    // Leave Balances
    std::vector<LeaveBalance> get_employee_balances(const std::string& emp_id, int year = 2026);
    LeaveBalance get_employee_balance_for_type(const std::string& emp_id, int type_id, int year = 2026);
    void init_balances_for_employee(const std::string& emp_id, int year = 2026);
    bool deduct_balance(const std::string& emp_id, int type_id, double days, int year = 2026);
    bool restore_balance(const std::string& emp_id, int type_id, double days, int year = 2026);
    bool set_employee_balance(const std::string& emp_id, int type_id, double allocated, double remaining, int year = 2026);

    // Holidays
    std::vector<Holiday> get_all_holidays();
    bool add_holiday(Holiday& h);
    bool delete_holiday(int holiday_id);

    // Departments
    std::vector<Department> get_all_departments();
    bool add_department(Department& d);
    bool delete_department(int dept_id);

    // Notifications
    std::vector<Notification> get_notifications_for_employee(const std::string& emp_id);
    void add_notification(const std::string& emp_id, const std::string& title, const std::string& msg, const std::string& type = "info");
    void mark_notifications_read(const std::string& emp_id);

    // Dashboard Statistics
    nlohmann::json get_admin_dashboard_stats();
    nlohmann::json get_employee_dashboard_stats(const std::string& emp_id);

private:
    DataManager() {}
    void seed_default_data();
    std::string current_timestamp();
    std::string generate_employee_id();
};

} // namespace leave_tracker

#endif // DATA_MANAGER_H
