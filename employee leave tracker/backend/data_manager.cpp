#include "data_manager.h"
#include "auth.h"
#include <fstream>
#include <sstream>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <algorithm>

#ifdef _WIN32
#include <direct.h>
#define MKDIR(d) _mkdir(d)
#else
#include <sys/stat.h>
#define MKDIR(d) mkdir(d, 0755)
#endif

namespace leave_tracker {

// ==========================================
// JSON SERIALIZERS
// ==========================================

nlohmann::json Employee::to_json(bool include_hash) const {
    nlohmann::json j = nlohmann::json::object();
    j["employee_id"] = employee_id;
    j["name"] = name;
    j["email"] = email;
    j["department"] = department;
    j["designation"] = designation;
    j["phone"] = phone;
    j["joining_date"] = joining_date;
    j["account_status"] = account_status;
    if (include_hash) {
        j["password_hash"] = password_hash;
    }
    return j;
}

nlohmann::json Admin::to_json() const {
    nlohmann::json j = nlohmann::json::object();
    j["admin_id"] = admin_id;
    j["username"] = username;
    j["name"] = name;
    j["email"] = email;
    return j;
}

nlohmann::json LeaveType::to_json() const {
    nlohmann::json j = nlohmann::json::object();
    j["id"] = id;
    j["code"] = code;
    j["name"] = name;
    j["description"] = description;
    j["default_allowance"] = default_allowance;
    j["max_consecutive_days"] = max_consecutive_days;
    j["eligibility"] = eligibility;
    j["requires_approval"] = requires_approval;
    return j;
}

nlohmann::json LeaveRequest::to_json() const {
    nlohmann::json j = nlohmann::json::object();
    j["leave_id"] = leave_id;
    j["employee_id"] = employee_id;
    j["leave_type_id"] = leave_type_id;
    j["start_date"] = start_date;
    j["end_date"] = end_date;
    j["total_days"] = total_days;
    j["is_half_day"] = is_half_day;
    j["reason"] = reason;
    j["supporting_doc"] = supporting_doc;
    j["status"] = status;
    j["admin_remark"] = admin_remark;
    j["applied_at"] = applied_at;
    j["decision_at"] = decision_at;
    j["employee_name"] = employee_name;
    j["department"] = department;
    j["leave_name"] = leave_name;
    j["leave_code"] = leave_code;
    return j;
}

nlohmann::json LeaveBalance::to_json() const {
    nlohmann::json j = nlohmann::json::object();
    j["balance_id"] = balance_id;
    j["employee_id"] = employee_id;
    j["leave_type_id"] = leave_type_id;
    j["allocated_days"] = allocated_days;
    j["used_days"] = used_days;
    j["remaining_days"] = remaining_days;
    j["year"] = year;
    j["leave_name"] = leave_name;
    j["leave_code"] = leave_code;
    return j;
}

nlohmann::json Holiday::to_json() const {
    nlohmann::json j = nlohmann::json::object();
    j["holiday_id"] = holiday_id;
    j["name"] = name;
    j["date"] = date;
    j["day_of_week"] = day_of_week;
    j["description"] = description;
    return j;
}

nlohmann::json Department::to_json() const {
    nlohmann::json j = nlohmann::json::object();
    j["department_id"] = department_id;
    j["name"] = name;
    j["code"] = code;
    j["description"] = description;
    return j;
}

nlohmann::json Notification::to_json() const {
    nlohmann::json j = nlohmann::json::object();
    j["notification_id"] = notification_id;
    j["employee_id"] = employee_id;
    j["title"] = title;
    j["message"] = message;
    j["type"] = type;
    j["created_at"] = created_at;
    j["is_read"] = is_read;
    return j;
}

// ==========================================
// STRING & FILE UTILITIES
// ==========================================

std::string DataManager::escape_text(const std::string& str) {
    std::string out;
    for (char c : str) {
        if (c == '|') out += "\\p";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\\') out += "\\\\";
        else out += c;
    }
    return out;
}

std::string DataManager::unescape_text(const std::string& str) {
    std::string out;
    for (size_t i = 0; i < str.size(); ++i) {
        if (str[i] == '\\' && i + 1 < str.size()) {
            char next = str[i + 1];
            if (next == 'p') { out += '|'; i++; }
            else if (next == 'n') { out += '\n'; i++; }
            else if (next == 'r') { out += '\r'; i++; }
            else if (next == '\\') { out += '\\'; i++; }
            else { out += str[i]; }
        } else {
            out += str[i];
        }
    }
    return out;
}

std::vector<std::string> DataManager::split(const std::string& str, char delimiter) {
    std::vector<std::string> tokens;
    std::string token;
    bool in_escape = false;

    for (size_t i = 0; i < str.size(); ++i) {
        char c = str[i];
        if (in_escape) {
            token += c;
            in_escape = false;
        } else if (c == '\\') {
            token += c;
            in_escape = true;
        } else if (c == delimiter) {
            tokens.push_back(token);
            token.clear();
        } else {
            token += c;
        }
    }
    tokens.push_back(token);
    return tokens;
}

std::string DataManager::current_timestamp() {
    std::time_t now = std::time(nullptr);
    char buf[64];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
    return std::string(buf);
}

std::string DataManager::generate_employee_id() {
    int max_num = 0;
    for (const auto& emp : employees_) {
        if (emp.employee_id.substr(0, 3) == "EMP") {
            try {
                int num = std::stoi(emp.employee_id.substr(3));
                if (num > max_num) max_num = num;
            } catch (...) {}
        }
    }
    std::ostringstream oss;
    oss << "EMP" << std::setw(3) << std::setfill('0') << (max_num + 1);
    return oss.str();
}

// ==========================================
// INITIALIZATION & FILE PERSISTENCE
// ==========================================

bool DataManager::init(const std::string& data_dir) {
    AppLockGuard<AppMutex> lock(mutex_);
    data_dir_ = data_dir;
    MKDIR(data_dir_.c_str());

    std::string emp_file = data_dir_ + "/employees.txt";
    std::ifstream test(emp_file.c_str());
    bool needs_seed = !test.good();
    test.close();

    if (needs_seed) {
        std::cout << "[Storage] Initializing new plain text files in " << data_dir_ << "/ ...\n";
        seed_default_data();
    } else {
        std::cout << "[Storage] Loading existing plain text data from " << data_dir_ << "/ ...\n";
        load_all_files();
    }

    std::cout << "[Storage] Database ready. Total employees: " << employees_.size()
              << ", leave requests: " << leave_requests_.size() << "\n";
    return true;
}

void DataManager::seed_default_data() {
    // 1. Seed Default Admin (admin / admin123)
    Admin admin;
    admin.admin_id = 1;
    admin.username = "admin";
    admin.password_hash = Auth::hashPassword("admin123");
    admin.name = "System Administrator";
    admin.email = "admin@company.com";
    admins_.push_back(admin);
    save_admins();

    // 2. Seed All 11 Required Leave Categories
    const struct {
        int id;
        const char* code;
        const char* name;
        const char* desc;
        double allowance;
        int max_consec;
        const char* elig;
    } kCategories[11] = {
        {1, "CL", "Casual Leave (CL)", "Short-term leave for urgent personal affairs or unexpected events.", 12.0, 3, "All"},
        {2, "SL", "Sick Leave (SL)", "Medical leave for illness, medical appointments, and recovery.", 10.0, 5, "All"},
        {3, "EL", "Earned Leave (EL)", "Paid annual vacation days accrued through continuous active service.", 15.0, 15, "All"},
        {4, "PL", "Privilege Leave (PL)", "Privilege time off for planned rest, wellness, and recreation.", 14.0, 10, "Confirmed"},
        {5, "ML", "Maternity Leave", "Statutory paid leave for expectant mothers and childbirth care.", 180.0, 180, "Female"},
        {6, "PL_PAT", "Paternity Leave", "Statutory leave for new fathers upon childbirth or infant adoption.", 15.0, 15, "Male"},
        {7, "SPL", "Special Leave", "Discretionary leave granted for bereavement, weddings, or emergencies.", 5.0, 5, "All"},
        {8, "CO", "Compensatory Off (CO)", "Compensatory rest credited for working on holidays or weekends.", 5.0, 2, "All"},
        {9, "STL", "Study Leave", "Educational leave for professional certifications and research.", 30.0, 30, "Confirmed"},
        {10, "HPL", "Half-Pay Leave", "Half-pay medical leave upon exhausting regular sick leave.", 20.0, 10, "Confirmed"},
        {11, "LWP", "Leave Without Pay (LWP)", "Authorized unpaid leave when all paid entitlements are exhausted.", 30.0, 30, "All"}
    };

    for (int i = 0; i < 11; i++) {
        LeaveType lt;
        lt.id = kCategories[i].id;
        lt.code = kCategories[i].code;
        lt.name = kCategories[i].name;
        lt.description = kCategories[i].desc;
        lt.default_allowance = kCategories[i].allowance;
        lt.max_consecutive_days = kCategories[i].max_consec;
        lt.eligibility = kCategories[i].elig;
        lt.requires_approval = 1;
        leave_types_.push_back(lt);
    }
    save_leave_types();

    // 3. Seed Standard Departments
    const char* depts[] = {"Engineering", "Marketing", "Human Resources", "Finance", "Sales", "Operations"};
    const char* dept_codes[] = {"ENG", "MKT", "HR", "FIN", "SLS", "OPS"};
    for (int i = 0; i < 6; i++) {
        Department d;
        d.department_id = next_department_id_++;
        d.name = depts[i];
        d.code = dept_codes[i];
        d.description = std::string(depts[i]) + " department operations";
        departments_.push_back(d);
    }
    save_departments();

    // 4. Seed Demo Employees
    Employee emp1;
    emp1.employee_id = "EMP001";
    emp1.name = "John Doe";
    emp1.email = "john.doe@company.com";
    emp1.password_hash = Auth::hashPassword("password123");
    emp1.department = "Engineering";
    emp1.designation = "Senior Software Engineer";
    emp1.phone = "+1 (555) 234-5678";
    emp1.joining_date = "2023-01-15";
    emp1.account_status = "Active";
    employees_.push_back(emp1);

    Employee emp2;
    emp2.employee_id = "EMP002";
    emp2.name = "Jane Smith";
    emp2.email = "jane.smith@company.com";
    emp2.password_hash = Auth::hashPassword("password123");
    emp2.department = "Marketing";
    emp2.designation = "Marketing Strategist";
    emp2.phone = "+1 (555) 987-6543";
    emp2.joining_date = "2023-08-20";
    emp2.account_status = "Active";
    employees_.push_back(emp2);

    Employee emp3;
    emp3.employee_id = "EMP003";
    emp3.name = "Robert Taylor";
    emp3.email = "robert.taylor@company.com";
    emp3.password_hash = Auth::hashPassword("password123");
    emp3.department = "Human Resources";
    emp3.designation = "HR Specialist";
    emp3.phone = "+1 (555) 456-7890";
    emp3.joining_date = "2022-04-10";
    emp3.account_status = "Active";
    employees_.push_back(emp3);

    save_employees();

    // 5. Initialize Balances for each employee across all 11 leave categories
    for (const auto& emp : employees_) {
        init_balances_for_employee(emp.employee_id, 2026);
    }
    save_leave_balances();

    // 6. Seed Sample Initial Leave Requests
    LeaveRequest req1;
    req1.leave_id = next_leave_id_++;
    req1.employee_id = "EMP001";
    req1.leave_type_id = 1; // Casual Leave
    req1.start_date = "2026-02-10";
    req1.end_date = "2026-02-11";
    req1.total_days = 2.0;
    req1.is_half_day = 0;
    req1.reason = "Attending family function out of town";
    req1.status = "Approved";
    req1.admin_remark = "Approved. Have a good time!";
    req1.applied_at = "2026-02-01 10:15:00";
    req1.decision_at = "2026-02-02 11:30:00";
    leave_requests_.push_back(req1);
    deduct_balance("EMP001", 1, 2.0, 2026);

    LeaveRequest req2;
    req2.leave_id = next_leave_id_++;
    req2.employee_id = "EMP001";
    req2.leave_type_id = 2; // Sick Leave
    req2.start_date = "2026-03-05";
    req2.end_date = "2026-03-05";
    req2.total_days = 0.5;
    req2.is_half_day = 1;
    req2.reason = "Dental checkup and appointment";
    req2.status = "Pending";
    req2.applied_at = "2026-03-01 09:20:00";
    leave_requests_.push_back(req2);

    LeaveRequest req3;
    req3.leave_id = next_leave_id_++;
    req3.employee_id = "EMP002";
    req3.leave_type_id = 3; // Earned Leave
    req3.start_date = "2026-04-14";
    req3.end_date = "2026-04-17";
    req3.total_days = 4.0;
    req3.is_half_day = 0;
    req3.reason = "Annual vacation trip with family";
    req3.status = "Pending";
    req3.applied_at = "2026-03-02 14:45:00";
    leave_requests_.push_back(req3);

    save_leave_requests();
    save_leave_balances();

    // 7. Seed 2026 Upcoming Holidays
    const struct {
        const char* name;
        const char* date;
        const char* day;
        const char* desc;
    } kHolidays[] = {
        {"New Year's Day", "2026-01-01", "Thursday", "Celebration of the New Year"},
        {"Republic Day", "2026-01-26", "Monday", "National celebration of Constitution"},
        {"Holi Festival", "2026-03-04", "Wednesday", "Festival of colors and spring"},
        {"Good Friday", "2026-04-03", "Friday", "Christian observance day"},
        {"Independence Day", "2026-08-15", "Saturday", "National Independence Day"},
        {"Mahatma Gandhi Jayanti", "2026-10-02", "Friday", "Birthday of Mahatma Gandhi"},
        {"Diwali (Deepavali)", "2026-11-08", "Sunday", "Festival of Lights celebration"},
        {"Christmas Day", "2026-12-25", "Friday", "Annual Christmas holiday"}
    };

    for (const auto& h : kHolidays) {
        Holiday hol;
        hol.holiday_id = next_holiday_id_++;
        hol.name = h.name;
        hol.date = h.date;
        hol.day_of_week = h.day;
        hol.description = h.desc;
        holidays_.push_back(hol);
    }
    save_holidays();

    // 8. Seed Welcome Notifications
    Notification n1;
    n1.notification_id = next_notification_id_++;
    n1.employee_id = "ALL";
    n1.title = "Welcome to Employee Leave Tracker";
    n1.message = "The 2026 annual leave policy and holiday calendar are now published.";
    n1.type = "info";
    n1.created_at = current_timestamp();
    n1.is_read = 0;
    notifications_.push_back(n1);

    Notification n2;
    n2.notification_id = next_notification_id_++;
    n2.employee_id = "EMP001";
    n2.title = "Leave Request Approved";
    n2.message = "Your Casual Leave request for Feb 10 - Feb 11 was Approved by Admin.";
    n2.type = "success";
    n2.created_at = "2026-02-02 11:30:00";
    n2.is_read = 0;
    notifications_.push_back(n2);

    save_notifications();
}

void DataManager::load_all_files() {
    // 1. Employees: employee_id|name|email|password_hash|department|designation|phone|joining_date|account_status
    employees_.clear();
    std::ifstream emp_in((data_dir_ + "/employees.txt").c_str());
    std::string line;
    while (std::getline(emp_in, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto tokens = split(line, '|');
        if (tokens.size() >= 9) {
            Employee e;
            e.employee_id = unescape_text(tokens[0]);
            e.name = unescape_text(tokens[1]);
            e.email = unescape_text(tokens[2]);
            e.password_hash = unescape_text(tokens[3]);
            e.department = unescape_text(tokens[4]);
            e.designation = unescape_text(tokens[5]);
            e.phone = unescape_text(tokens[6]);
            e.joining_date = unescape_text(tokens[7]);
            e.account_status = unescape_text(tokens[8]);
            employees_.push_back(e);
        }
    }
    emp_in.close();

    // 2. Admins: admin_id|username|password_hash|name|email
    admins_.clear();
    std::ifstream adm_in((data_dir_ + "/admins.txt").c_str());
    while (std::getline(adm_in, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto tokens = split(line, '|');
        if (tokens.size() >= 5) {
            Admin a;
            a.admin_id = std::stoi(tokens[0]);
            a.username = unescape_text(tokens[1]);
            a.password_hash = unescape_text(tokens[2]);
            a.name = unescape_text(tokens[3]);
            a.email = unescape_text(tokens[4]);
            admins_.push_back(a);
        }
    }
    adm_in.close();

    // 3. Leave Types: id|code|name|description|default_allowance|max_consecutive_days|eligibility|requires_approval
    leave_types_.clear();
    std::ifstream lt_in((data_dir_ + "/leave_types.txt").c_str());
    while (std::getline(lt_in, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto tokens = split(line, '|');
        if (tokens.size() >= 8) {
            LeaveType lt;
            lt.id = std::stoi(tokens[0]);
            lt.code = unescape_text(tokens[1]);
            lt.name = unescape_text(tokens[2]);
            lt.description = unescape_text(tokens[3]);
            lt.default_allowance = std::stod(tokens[4]);
            lt.max_consecutive_days = std::stoi(tokens[5]);
            lt.eligibility = unescape_text(tokens[6]);
            lt.requires_approval = std::stoi(tokens[7]);
            leave_types_.push_back(lt);
        }
    }
    lt_in.close();

    // 4. Leave Requests: leave_id|employee_id|leave_type_id|start_date|end_date|total_days|is_half_day|reason|supporting_doc|status|admin_remark|applied_at|decision_at
    leave_requests_.clear();
    std::ifstream lr_in((data_dir_ + "/leave_requests.txt").c_str());
    while (std::getline(lr_in, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto tokens = split(line, '|');
        if (tokens.size() >= 13) {
            LeaveRequest lr;
            lr.leave_id = std::stoi(tokens[0]);
            lr.employee_id = unescape_text(tokens[1]);
            lr.leave_type_id = std::stoi(tokens[2]);
            lr.start_date = unescape_text(tokens[3]);
            lr.end_date = unescape_text(tokens[4]);
            lr.total_days = std::stod(tokens[5]);
            lr.is_half_day = std::stoi(tokens[6]);
            lr.reason = unescape_text(tokens[7]);
            lr.supporting_doc = unescape_text(tokens[8]);
            lr.status = unescape_text(tokens[9]);
            lr.admin_remark = unescape_text(tokens[10]);
            lr.applied_at = unescape_text(tokens[11]);
            lr.decision_at = unescape_text(tokens[12]);
            if (lr.leave_id >= next_leave_id_) next_leave_id_ = lr.leave_id + 1;
            leave_requests_.push_back(lr);
        }
    }
    lr_in.close();

    // 5. Leave Balances: balance_id|employee_id|leave_type_id|allocated_days|used_days|remaining_days|year
    leave_balances_.clear();
    std::ifstream lb_in((data_dir_ + "/leave_balances.txt").c_str());
    while (std::getline(lb_in, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto tokens = split(line, '|');
        if (tokens.size() >= 7) {
            LeaveBalance b;
            b.balance_id = std::stoi(tokens[0]);
            b.employee_id = unescape_text(tokens[1]);
            b.leave_type_id = std::stoi(tokens[2]);
            b.allocated_days = std::stod(tokens[3]);
            b.used_days = std::stod(tokens[4]);
            b.remaining_days = std::stod(tokens[5]);
            b.year = std::stoi(tokens[6]);
            if (b.balance_id >= next_balance_id_) next_balance_id_ = b.balance_id + 1;
            leave_balances_.push_back(b);
        }
    }
    lb_in.close();

    // 6. Holidays: holiday_id|name|date|day_of_week|description
    holidays_.clear();
    std::ifstream hol_in((data_dir_ + "/holidays.txt").c_str());
    while (std::getline(hol_in, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto tokens = split(line, '|');
        if (tokens.size() >= 5) {
            Holiday h;
            h.holiday_id = std::stoi(tokens[0]);
            h.name = unescape_text(tokens[1]);
            h.date = unescape_text(tokens[2]);
            h.day_of_week = unescape_text(tokens[3]);
            h.description = unescape_text(tokens[4]);
            if (h.holiday_id >= next_holiday_id_) next_holiday_id_ = h.holiday_id + 1;
            holidays_.push_back(h);
        }
    }
    hol_in.close();

    // 7. Departments: department_id|name|code|description
    departments_.clear();
    std::ifstream dep_in((data_dir_ + "/departments.txt").c_str());
    while (std::getline(dep_in, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto tokens = split(line, '|');
        if (tokens.size() >= 4) {
            Department d;
            d.department_id = std::stoi(tokens[0]);
            d.name = unescape_text(tokens[1]);
            d.code = unescape_text(tokens[2]);
            d.description = unescape_text(tokens[3]);
            if (d.department_id >= next_department_id_) next_department_id_ = d.department_id + 1;
            departments_.push_back(d);
        }
    }
    dep_in.close();

    // 8. Notifications: notification_id|employee_id|title|message|type|created_at|is_read
    notifications_.clear();
    std::ifstream notif_in((data_dir_ + "/notifications.txt").c_str());
    while (std::getline(notif_in, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto tokens = split(line, '|');
        if (tokens.size() >= 7) {
            Notification n;
            n.notification_id = std::stoi(tokens[0]);
            n.employee_id = unescape_text(tokens[1]);
            n.title = unescape_text(tokens[2]);
            n.message = unescape_text(tokens[3]);
            n.type = unescape_text(tokens[4]);
            n.created_at = unescape_text(tokens[5]);
            n.is_read = std::stoi(tokens[6]);
            if (n.notification_id >= next_notification_id_) next_notification_id_ = n.notification_id + 1;
            notifications_.push_back(n);
        }
    }
    notif_in.close();
}

void DataManager::save_employees() {
    std::ofstream out((data_dir_ + "/employees.txt").c_str());
    out << "# employee_id|name|email|password_hash|department|designation|phone|joining_date|account_status\n";
    for (const auto& e : employees_) {
        out << escape_text(e.employee_id) << "|"
            << escape_text(e.name) << "|"
            << escape_text(e.email) << "|"
            << escape_text(e.password_hash) << "|"
            << escape_text(e.department) << "|"
            << escape_text(e.designation) << "|"
            << escape_text(e.phone) << "|"
            << escape_text(e.joining_date) << "|"
            << escape_text(e.account_status) << "\n";
    }
    out.close();
}

void DataManager::save_admins() {
    std::ofstream out((data_dir_ + "/admins.txt").c_str());
    out << "# admin_id|username|password_hash|name|email\n";
    for (const auto& a : admins_) {
        out << a.admin_id << "|"
            << escape_text(a.username) << "|"
            << escape_text(a.password_hash) << "|"
            << escape_text(a.name) << "|"
            << escape_text(a.email) << "\n";
    }
    out.close();
}

void DataManager::save_leave_types() {
    std::ofstream out((data_dir_ + "/leave_types.txt").c_str());
    out << "# id|code|name|description|default_allowance|max_consecutive_days|eligibility|requires_approval\n";
    for (const auto& lt : leave_types_) {
        out << lt.id << "|"
            << escape_text(lt.code) << "|"
            << escape_text(lt.name) << "|"
            << escape_text(lt.description) << "|"
            << lt.default_allowance << "|"
            << lt.max_consecutive_days << "|"
            << escape_text(lt.eligibility) << "|"
            << lt.requires_approval << "\n";
    }
    out.close();
}

void DataManager::save_leave_requests() {
    std::ofstream out((data_dir_ + "/leave_requests.txt").c_str());
    out << "# leave_id|employee_id|leave_type_id|start_date|end_date|total_days|is_half_day|reason|supporting_doc|status|admin_remark|applied_at|decision_at\n";
    for (const auto& lr : leave_requests_) {
        out << lr.leave_id << "|"
            << escape_text(lr.employee_id) << "|"
            << lr.leave_type_id << "|"
            << escape_text(lr.start_date) << "|"
            << escape_text(lr.end_date) << "|"
            << lr.total_days << "|"
            << lr.is_half_day << "|"
            << escape_text(lr.reason) << "|"
            << escape_text(lr.supporting_doc) << "|"
            << escape_text(lr.status) << "|"
            << escape_text(lr.admin_remark) << "|"
            << escape_text(lr.applied_at) << "|"
            << escape_text(lr.decision_at) << "\n";
    }
    out.close();
}

void DataManager::save_leave_balances() {
    std::ofstream out((data_dir_ + "/leave_balances.txt").c_str());
    out << "# balance_id|employee_id|leave_type_id|allocated_days|used_days|remaining_days|year\n";
    for (const auto& b : leave_balances_) {
        out << b.balance_id << "|"
            << escape_text(b.employee_id) << "|"
            << b.leave_type_id << "|"
            << b.allocated_days << "|"
            << b.used_days << "|"
            << b.remaining_days << "|"
            << b.year << "\n";
    }
    out.close();
}

void DataManager::save_holidays() {
    std::ofstream out((data_dir_ + "/holidays.txt").c_str());
    out << "# holiday_id|name|date|day_of_week|description\n";
    for (const auto& h : holidays_) {
        out << h.holiday_id << "|"
            << escape_text(h.name) << "|"
            << escape_text(h.date) << "|"
            << escape_text(h.day_of_week) << "|"
            << escape_text(h.description) << "\n";
    }
    out.close();
}

void DataManager::save_departments() {
    std::ofstream out((data_dir_ + "/departments.txt").c_str());
    out << "# department_id|name|code|description\n";
    for (const auto& d : departments_) {
        out << d.department_id << "|"
            << escape_text(d.name) << "|"
            << escape_text(d.code) << "|"
            << escape_text(d.description) << "\n";
    }
    out.close();
}

void DataManager::save_notifications() {
    std::ofstream out((data_dir_ + "/notifications.txt").c_str());
    out << "# notification_id|employee_id|title|message|type|created_at|is_read\n";
    for (const auto& n : notifications_) {
        out << n.notification_id << "|"
            << escape_text(n.employee_id) << "|"
            << escape_text(n.title) << "|"
            << escape_text(n.message) << "|"
            << escape_text(n.type) << "|"
            << escape_text(n.created_at) << "|"
            << n.is_read << "\n";
    }
    out.close();
}

// ==========================================
// EMPLOYEES CRUD
// ==========================================

std::vector<Employee> DataManager::get_all_employees() {
    AppLockGuard<AppMutex> lock(mutex_);
    return employees_;
}

Employee DataManager::get_employee_by_id(const std::string& emp_id) {
    AppLockGuard<AppMutex> lock(mutex_);
    for (const auto& e : employees_) {
        if (e.employee_id == emp_id) return e;
    }
    return Employee();
}

Employee DataManager::get_employee_by_email(const std::string& email) {
    AppLockGuard<AppMutex> lock(mutex_);
    std::string lower_email = email;
    std::transform(lower_email.begin(), lower_email.end(), lower_email.begin(), ::tolower);

    for (const auto& e : employees_) {
        std::string e_email = e.email;
        std::transform(e_email.begin(), e_email.end(), e_email.begin(), ::tolower);
        if (e_email == lower_email) return e;
    }
    return Employee();
}

bool DataManager::add_employee(Employee& emp) {
    AppLockGuard<AppMutex> lock(mutex_);

    // Check duplicate email
    std::string lower_email = emp.email;
    std::transform(lower_email.begin(), lower_email.end(), lower_email.begin(), ::tolower);
    for (const auto& e : employees_) {
        std::string e_email = e.email;
        std::transform(e_email.begin(), e_email.end(), e_email.begin(), ::tolower);
        if (e_email == lower_email) return false;
    }

    if (emp.employee_id.empty()) {
        emp.employee_id = generate_employee_id();
    } else {
        // Prevent duplicate ID
        for (const auto& e : employees_) {
            if (e.employee_id == emp.employee_id) return false;
        }
    }

    if (emp.account_status.empty()) emp.account_status = "Active";
    if (emp.joining_date.empty()) emp.joining_date = "2026-01-01";

    employees_.push_back(emp);
    save_employees();

    // Allocate default balances for all 11 leave categories
    init_balances_for_employee(emp.employee_id, 2026);
    save_leave_balances();

    // Add welcome notification
    add_notification(emp.employee_id, "Welcome to Employee Leave Tracker", "Your employee account has been created successfully.", "success");

    return true;
}

bool DataManager::update_employee(const Employee& emp) {
    AppLockGuard<AppMutex> lock(mutex_);
    for (auto& e : employees_) {
        if (e.employee_id == emp.employee_id) {
            if (!emp.name.empty()) e.name = emp.name;
            if (!emp.department.empty()) e.department = emp.department;
            if (!emp.designation.empty()) e.designation = emp.designation;
            if (!emp.phone.empty()) e.phone = emp.phone;
            if (!emp.account_status.empty()) e.account_status = emp.account_status;
            if (!emp.joining_date.empty()) e.joining_date = emp.joining_date;
            if (!emp.password_hash.empty()) e.password_hash = emp.password_hash;
            save_employees();
            return true;
        }
    }
    return false;
}

bool DataManager::delete_employee(const std::string& emp_id) {
    AppLockGuard<AppMutex> lock(mutex_);
    auto it = std::remove_if(employees_.begin(), employees_.end(), [&](const Employee& e) {
        return e.employee_id == emp_id;
    });

    if (it != employees_.end()) {
        employees_.erase(it, employees_.end());
        save_employees();

        // Also clean up balances
        auto bit = std::remove_if(leave_balances_.begin(), leave_balances_.end(), [&](const LeaveBalance& b) {
            return b.employee_id == emp_id;
        });
        leave_balances_.erase(bit, leave_balances_.end());
        save_leave_balances();

        return true;
    }
    return false;
}

bool DataManager::change_employee_password(const std::string& emp_id, const std::string& old_pass, const std::string& new_pass) {
    AppLockGuard<AppMutex> lock(mutex_);
    for (auto& e : employees_) {
        if (e.employee_id == emp_id) {
            if (!Auth::verifyPassword(old_pass, e.password_hash)) {
                return false;
            }
            e.password_hash = Auth::hashPassword(new_pass);
            save_employees();
            return true;
        }
    }
    return false;
}

// ==========================================
// ADMINS
// ==========================================

Admin DataManager::get_admin_by_username(const std::string& username) {
    AppLockGuard<AppMutex> lock(mutex_);
    for (const auto& a : admins_) {
        if (a.username == username) return a;
    }
    return Admin();
}

bool DataManager::update_admin_password(const std::string& username, const std::string& old_pass, const std::string& new_pass) {
    AppLockGuard<AppMutex> lock(mutex_);
    for (auto& a : admins_) {
        if (a.username == username) {
            if (!Auth::verifyPassword(old_pass, a.password_hash)) {
                return false;
            }
            a.password_hash = Auth::hashPassword(new_pass);
            save_admins();
            return true;
        }
    }
    return false;
}

// ==========================================
// LEAVE TYPES
// ==========================================

std::vector<LeaveType> DataManager::get_all_leave_types() {
    AppLockGuard<AppMutex> lock(mutex_);
    return leave_types_;
}

LeaveType DataManager::get_leave_type_by_id(int id) {
    AppLockGuard<AppMutex> lock(mutex_);
    for (const auto& lt : leave_types_) {
        if (lt.id == id) return lt;
    }
    return LeaveType();
}

bool DataManager::update_leave_type(const LeaveType& lt, bool sync_existing_employees) {
    AppLockGuard<AppMutex> lock(mutex_);
    for (auto& item : leave_types_) {
        if (item.id == lt.id) {
            double old_allowance = item.default_allowance;
            item.name = lt.name;
            item.description = lt.description;
            item.default_allowance = lt.default_allowance;
            item.max_consecutive_days = lt.max_consecutive_days;
            item.eligibility = lt.eligibility;
            item.requires_approval = lt.requires_approval;
            save_leave_types();

            if (sync_existing_employees && old_allowance != lt.default_allowance) {
                double diff = lt.default_allowance - old_allowance;
                for (auto& b : leave_balances_) {
                    if (b.leave_type_id == lt.id && b.year == 2026) {
                        b.allocated_days = lt.default_allowance;
                        b.remaining_days += diff;
                        if (b.remaining_days < 0) b.remaining_days = 0;
                    }
                }
                save_leave_balances();
            }
            return true;
        }
    }
    return false;
}

// ==========================================
// LEAVE BALANCES
// ==========================================

void DataManager::init_balances_for_employee(const std::string& emp_id, int year) {
    for (const auto& lt : leave_types_) {
        bool found = false;
        for (const auto& b : leave_balances_) {
            if (b.employee_id == emp_id && b.leave_type_id == lt.id && b.year == year) {
                found = true;
                break;
            }
        }
        if (!found) {
            LeaveBalance nb;
            nb.balance_id = next_balance_id_++;
            nb.employee_id = emp_id;
            nb.leave_type_id = lt.id;
            nb.allocated_days = lt.default_allowance;
            nb.used_days = 0.0;
            nb.remaining_days = lt.default_allowance;
            nb.year = year;
            leave_balances_.push_back(nb);
        }
    }
}

std::vector<LeaveBalance> DataManager::get_employee_balances(const std::string& emp_id, int year) {
    AppLockGuard<AppMutex> lock(mutex_);
    std::vector<LeaveBalance> res;

    std::map<int, LeaveType> lt_map;
    for (const auto& lt : leave_types_) lt_map[lt.id] = lt;

    for (const auto& b : leave_balances_) {
        if (b.employee_id == emp_id && b.year == year) {
            LeaveBalance item = b;
            if (lt_map.count(item.leave_type_id)) {
                item.leave_name = lt_map[item.leave_type_id].name;
                item.leave_code = lt_map[item.leave_type_id].code;
            }
            res.push_back(item);
        }
    }
    return res;
}

LeaveBalance DataManager::get_employee_balance_for_type(const std::string& emp_id, int type_id, int year) {
    AppLockGuard<AppMutex> lock(mutex_);
    for (const auto& b : leave_balances_) {
        if (b.employee_id == emp_id && b.leave_type_id == type_id && b.year == year) {
            return b;
        }
    }
    return LeaveBalance();
}

bool DataManager::deduct_balance(const std::string& emp_id, int type_id, double days, int year) {
    for (auto& b : leave_balances_) {
        if (b.employee_id == emp_id && b.leave_type_id == type_id && b.year == year) {
            b.used_days += days;
            b.remaining_days -= days;
            if (b.remaining_days < 0) b.remaining_days = 0;
            save_leave_balances();
            return true;
        }
    }
    return false;
}

bool DataManager::restore_balance(const std::string& emp_id, int type_id, double days, int year) {
    for (auto& b : leave_balances_) {
        if (b.employee_id == emp_id && b.leave_type_id == type_id && b.year == year) {
            b.used_days -= days;
            if (b.used_days < 0) b.used_days = 0;
            b.remaining_days += days;
            if (b.remaining_days > b.allocated_days) b.remaining_days = b.allocated_days;
            save_leave_balances();
            return true;
        }
    }
    return false;
}

bool DataManager::set_employee_balance(const std::string& emp_id, int type_id, double allocated, double remaining, int year) {
    AppLockGuard<AppMutex> lock(mutex_);
    for (auto& b : leave_balances_) {
        if (b.employee_id == emp_id && b.leave_type_id == type_id && b.year == year) {
            b.allocated_days = allocated;
            b.remaining_days = remaining;
            b.used_days = allocated - remaining;
            if (b.used_days < 0) b.used_days = 0;
            save_leave_balances();
            return true;
        }
    }

    LeaveBalance nb;
    nb.balance_id = next_balance_id_++;
    nb.employee_id = emp_id;
    nb.leave_type_id = type_id;
    nb.allocated_days = allocated;
    nb.remaining_days = remaining;
    nb.used_days = (allocated > remaining) ? (allocated - remaining) : 0.0;
    nb.year = year;
    leave_balances_.push_back(nb);
    save_leave_balances();
    return true;
}

// ==========================================
// LEAVE REQUESTS & APPROVALS
// ==========================================

bool DataManager::check_overlapping_leave(const std::string& emp_id, const std::string& start, const std::string& end) {
    for (const auto& lr : leave_requests_) {
        if (lr.employee_id == emp_id && (lr.status == "Pending" || lr.status == "Approved")) {
            // Overlap condition: !(req.end < lr.start || req.start > lr.end)
            if (!(end < lr.start_date || start > lr.end_date)) {
                return true;
            }
        }
    }
    return false;
}

bool DataManager::add_leave_request(LeaveRequest& req) {
    AppLockGuard<AppMutex> lock(mutex_);

    // 1. Check date validity
    if (req.start_date > req.end_date) return false;

    // 2. Check overlap
    if (check_overlapping_leave(req.employee_id, req.start_date, req.end_date)) {
        return false;
    }

    // 3. Check sufficient balance
    LeaveBalance bal;
    bool found_bal = false;
    for (const auto& b : leave_balances_) {
        if (b.employee_id == req.employee_id && b.leave_type_id == req.leave_type_id && b.year == 2026) {
            bal = b;
            found_bal = true;
            break;
        }
    }

    if (!found_bal || bal.remaining_days < req.total_days) {
        return false;
    }

    req.leave_id = next_leave_id_++;
    req.status = "Pending";
    req.applied_at = current_timestamp();
    req.decision_at = "";
    req.admin_remark = "";

    leave_requests_.push_back(req);
    save_leave_requests();

    // Add confirmation notification
    add_notification(req.employee_id, "Leave Request Submitted",
                     "Your application for " + std::to_string(req.total_days).substr(0, 3) + " days leave is Pending review.", "info");

    return true;
}

std::vector<LeaveRequest> DataManager::get_all_leave_requests() {
    AppLockGuard<AppMutex> lock(mutex_);
    std::vector<LeaveRequest> res = leave_requests_;

    std::map<std::string, Employee> emp_map;
    for (const auto& e : employees_) emp_map[e.employee_id] = e;

    std::map<int, LeaveType> lt_map;
    for (const auto& lt : leave_types_) lt_map[lt.id] = lt;

    for (auto& item : res) {
        if (emp_map.count(item.employee_id)) {
            item.employee_name = emp_map[item.employee_id].name;
            item.department = emp_map[item.employee_id].department;
        }
        if (lt_map.count(item.leave_type_id)) {
            item.leave_name = lt_map[item.leave_type_id].name;
            item.leave_code = lt_map[item.leave_type_id].code;
        }
    }

    std::reverse(res.begin(), res.end());
    return res;
}

std::vector<LeaveRequest> DataManager::get_leaves_by_employee(const std::string& emp_id) {
    AppLockGuard<AppMutex> lock(mutex_);
    std::vector<LeaveRequest> res;

    std::map<int, LeaveType> lt_map;
    for (const auto& lt : leave_types_) lt_map[lt.id] = lt;

    for (const auto& lr : leave_requests_) {
        if (lr.employee_id == emp_id) {
            LeaveRequest item = lr;
            if (lt_map.count(item.leave_type_id)) {
                item.leave_name = lt_map[item.leave_type_id].name;
                item.leave_code = lt_map[item.leave_type_id].code;
            }
            res.push_back(item);
        }
    }

    std::reverse(res.begin(), res.end());
    return res;
}

LeaveRequest DataManager::get_leave_by_id(int leave_id) {
    AppLockGuard<AppMutex> lock(mutex_);
    for (const auto& lr : leave_requests_) {
        if (lr.leave_id == leave_id) {
            LeaveRequest item = lr;
            for (const auto& e : employees_) {
                if (e.employee_id == item.employee_id) {
                    item.employee_name = e.name;
                    item.department = e.department;
                    break;
                }
            }
            for (const auto& lt : leave_types_) {
                if (lt.id == item.leave_type_id) {
                    item.leave_name = lt.name;
                    item.leave_code = lt.code;
                    break;
                }
            }
            return item;
        }
    }
    return LeaveRequest();
}

bool DataManager::approve_leave_request(int leave_id, const std::string& admin_remark) {
    AppLockGuard<AppMutex> lock(mutex_);
    for (auto& lr : leave_requests_) {
        if (lr.leave_id == leave_id) {
            if (lr.status == "Approved") {
                // Prevent multiple deductions
                return true;
            }

            lr.status = "Approved";
            lr.admin_remark = admin_remark;
            lr.decision_at = current_timestamp();

            // Deduct leave balance
            deduct_balance(lr.employee_id, lr.leave_type_id, lr.total_days, 2026);
            save_leave_requests();

            add_notification(lr.employee_id, "Leave Request Approved",
                             "Your leave request (#" + std::to_string(leave_id) + ") was Approved. Remark: " + (admin_remark.empty() ? "None" : admin_remark), "success");
            return true;
        }
    }
    return false;
}

bool DataManager::reject_leave_request(int leave_id, const std::string& admin_remark) {
    AppLockGuard<AppMutex> lock(mutex_);
    for (auto& lr : leave_requests_) {
        if (lr.leave_id == leave_id) {
            if (lr.status == "Approved") {
                // Restore balance if it was previously approved
                restore_balance(lr.employee_id, lr.leave_type_id, lr.total_days, 2026);
            }

            lr.status = "Rejected";
            lr.admin_remark = admin_remark;
            lr.decision_at = current_timestamp();
            save_leave_requests();

            add_notification(lr.employee_id, "Leave Request Rejected",
                             "Your leave request (#" + std::to_string(leave_id) + ") was Rejected. Reason: " + (admin_remark.empty() ? "Policy requirements not met" : admin_remark), "danger");
            return true;
        }
    }
    return false;
}

bool DataManager::cancel_leave_request(int leave_id, const std::string& emp_id) {
    AppLockGuard<AppMutex> lock(mutex_);
    for (auto& lr : leave_requests_) {
        if (lr.leave_id == leave_id && lr.employee_id == emp_id) {
            if (lr.status == "Cancelled") return true;

            if (lr.status == "Approved") {
                // Restore balance
                restore_balance(lr.employee_id, lr.leave_type_id, lr.total_days, 2026);
            }

            lr.status = "Cancelled";
            lr.decision_at = current_timestamp();
            save_leave_requests();

            add_notification(lr.employee_id, "Leave Cancelled", "Leave request #" + std::to_string(leave_id) + " was cancelled.", "warning");
            return true;
        }
    }
    return false;
}

// ==========================================
// HOLIDAYS & DEPARTMENTS & NOTIFICATIONS
// ==========================================

std::vector<Holiday> DataManager::get_all_holidays() {
    AppLockGuard<AppMutex> lock(mutex_);
    return holidays_;
}

bool DataManager::add_holiday(Holiday& h) {
    AppLockGuard<AppMutex> lock(mutex_);
    h.holiday_id = next_holiday_id_++;
    holidays_.push_back(h);
    save_holidays();
    return true;
}

bool DataManager::delete_holiday(int holiday_id) {
    AppLockGuard<AppMutex> lock(mutex_);
    auto it = std::remove_if(holidays_.begin(), holidays_.end(), [&](const Holiday& h) {
        return h.holiday_id == holiday_id;
    });
    if (it != holidays_.end()) {
        holidays_.erase(it, holidays_.end());
        save_holidays();
        return true;
    }
    return false;
}

std::vector<Department> DataManager::get_all_departments() {
    AppLockGuard<AppMutex> lock(mutex_);
    return departments_;
}

bool DataManager::add_department(Department& d) {
    AppLockGuard<AppMutex> lock(mutex_);
    d.department_id = next_department_id_++;
    departments_.push_back(d);
    save_departments();
    return true;
}

bool DataManager::delete_department(int dept_id) {
    AppLockGuard<AppMutex> lock(mutex_);
    auto it = std::remove_if(departments_.begin(), departments_.end(), [&](const Department& d) {
        return d.department_id == dept_id;
    });
    if (it != departments_.end()) {
        departments_.erase(it, departments_.end());
        save_departments();
        return true;
    }
    return false;
}

std::vector<Notification> DataManager::get_notifications_for_employee(const std::string& emp_id) {
    AppLockGuard<AppMutex> lock(mutex_);
    std::vector<Notification> res;
    for (const auto& n : notifications_) {
        if (n.employee_id == "ALL" || n.employee_id == emp_id) {
            res.push_back(n);
        }
    }
    std::reverse(res.begin(), res.end());
    return res;
}

void DataManager::add_notification(const std::string& emp_id, const std::string& title, const std::string& msg, const std::string& type) {
    Notification n;
    n.notification_id = next_notification_id_++;
    n.employee_id = emp_id;
    n.title = title;
    n.message = msg;
    n.type = type;
    n.created_at = current_timestamp();
    n.is_read = 0;
    notifications_.push_back(n);
    save_notifications();
}

void DataManager::mark_notifications_read(const std::string& emp_id) {
    AppLockGuard<AppMutex> lock(mutex_);
    for (auto& n : notifications_) {
        if (n.employee_id == "ALL" || n.employee_id == emp_id) {
            n.is_read = 1;
        }
    }
    save_notifications();
}

// ==========================================
// DASHBOARD METRICS
// ==========================================

nlohmann::json DataManager::get_admin_dashboard_stats() {
    AppLockGuard<AppMutex> lock(mutex_);
    nlohmann::json stats = nlohmann::json::object();

    int total_emp = static_cast<int>(employees_.size());
    int active_emp = 0;
    for (const auto& e : employees_) {
        if (e.account_status == "Active") active_emp++;
    }

    int pending_req = 0;
    int approved_req = 0;
    int rejected_req = 0;
    int cancelled_req = 0;

    std::map<std::string, int> dept_requests;
    std::map<std::string, int> type_requests;
    std::map<int, std::string> lt_names;
    for (const auto& lt : leave_types_) lt_names[lt.id] = lt.name;

    std::map<std::string, std::string> emp_dept;
    for (const auto& e : employees_) emp_dept[e.employee_id] = e.department;

    for (const auto& lr : leave_requests_) {
        if (lr.status == "Pending") pending_req++;
        else if (lr.status == "Approved") approved_req++;
        else if (lr.status == "Rejected") rejected_req++;
        else if (lr.status == "Cancelled") cancelled_req++;

        std::string dept = emp_dept.count(lr.employee_id) ? emp_dept[lr.employee_id] : "Other";
        dept_requests[dept]++;

        std::string tname = lt_names.count(lr.leave_type_id) ? lt_names[lr.leave_type_id] : "Other";
        type_requests[tname]++;
    }

    stats["total_employees"] = total_emp;
    stats["active_employees"] = active_emp;
    stats["total_requests"] = static_cast<int>(leave_requests_.size());
    stats["pending_requests"] = pending_req;
    stats["approved_requests"] = approved_req;
    stats["rejected_requests"] = rejected_req;
    stats["cancelled_requests"] = cancelled_req;

    nlohmann::json dept_arr = nlohmann::json::array();
    for (const auto& kv : dept_requests) {
        nlohmann::json dj = nlohmann::json::object();
        dj["department"] = kv.first;
        dj["count"] = kv.second;
        dept_arr.push_back(dj);
    }
    stats["department_stats"] = dept_arr;

    nlohmann::json type_arr = nlohmann::json::array();
    for (const auto& kv : type_requests) {
        nlohmann::json tj = nlohmann::json::object();
        tj["leave_type"] = kv.first;
        tj["count"] = kv.second;
        type_arr.push_back(tj);
    }
    stats["type_stats"] = type_arr;

    return stats;
}

nlohmann::json DataManager::get_employee_dashboard_stats(const std::string& emp_id) {
    AppLockGuard<AppMutex> lock(mutex_);
    nlohmann::json stats = nlohmann::json::object();

    double total_allocated = 0;
    double available_balance = 0;
    double used_balance = 0;

    for (const auto& b : leave_balances_) {
        if (b.employee_id == emp_id && b.year == 2026) {
            total_allocated += b.allocated_days;
            available_balance += b.remaining_days;
            used_balance += b.used_days;
        }
    }

    int pending_req = 0;
    int approved_req = 0;
    int rejected_req = 0;
    int cancelled_req = 0;

    for (const auto& lr : leave_requests_) {
        if (lr.employee_id == emp_id) {
            if (lr.status == "Pending") pending_req++;
            else if (lr.status == "Approved") approved_req++;
            else if (lr.status == "Rejected") rejected_req++;
            else if (lr.status == "Cancelled") cancelled_req++;
        }
    }

    stats["total_allocated"] = total_allocated;
    stats["available_balance"] = available_balance;
    stats["used_balance"] = used_balance;
    stats["pending_requests"] = pending_req;
    stats["approved_requests"] = approved_req;
    stats["rejected_requests"] = rejected_req;
    stats["cancelled_requests"] = cancelled_req;
    stats["total_requests"] = pending_req + approved_req + rejected_req + cancelled_req;

    return stats;
}

} // namespace leave_tracker
