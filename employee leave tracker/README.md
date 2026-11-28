# Employee Leave Tracker — Employee Leave Management System

> **Enterprise-Grade HRMS built strictly with Pure Vanilla Frontend (HTML5, CSS3, ES6+ JavaScript), a high-speed C++ REST Backend Server, and Plain `.txt` File Persistent Storage (NO SQL / NO SQLite).**

---

## 📋 Table of Contents
1. [Project Overview](#1-project-overview)
2. [Technology Stack & Strict Requirements](#2-technology-stack--strict-requirements)
3. [All 11 Leave Categories](#3-all-11-leave-categories)
4. [System Architecture](#4-system-architecture)
5. [Plain Text File Database Architecture](#5-plain-text-file-database-architecture)
6. [User Roles & Functional Modules](#6-user-roles--functional-modules)
7. [REST API Documentation](#7-rest-api-documentation)
8. [Pre-configured Demo Credentials](#8-pre-configured-demo-credentials)
9. [Build & Execution Guide](#9-build--execution-guide)
10. [Testing & Verification Guide](#10-testing--verification-guide)

---

## 1. Project Overview

**Employee Leave Tracker** is an enterprise-grade Human Resource Management System (HRMS) designed to automate employee leave requests, policy enforcement, quota tracking, and managerial approval workflows.

### Key Highlights:
- **Zero Frontend Frameworks**: Built using pure semantic HTML5, CSS3 Custom Properties (variables), Flexbox/Grid, and modular Vanilla JavaScript (ES6+).
- **Pure C++ REST Backend**: Uses a multithread-safe Winsock2 HTTP server engine (`cpp-httplib` standard) and lightweight header-only JSON serialization.
- **Strictly Plain `.txt` File Storage**: Absolutely **NO SQL, NO SQLite, NO MySQL, NO MongoDB**. All records (employees, administrators, leave requests, leave quotas, holidays, departments, notifications) are persisted in plain text files in the `data/` directory with atomic line updates and safe delimiters.
- **All 11 Standard Leave Categories**: Casual, Sick, Earned, Privilege, Maternity, Paternity, Special, Comp-Off, Study, Half-Pay, and Leave Without Pay (LWP).
- **Full-Day & Half-Day Support**: Configurable 0.5-day duration option with business day calculation (skipping weekends).
- **Light & Dark Theme**: Sleek SaaS visual aesthetic with adaptive theme toggling.

---

## 2. Technology Stack & Strict Requirements

| Layer | Technologies Used | Compliance |
|---|---|---|
| **Frontend** | HTML5, CSS3, Vanilla JavaScript (ES6+) | No React, Angular, Vue, Bootstrap, Tailwind, or jQuery |
| **Backend** | C++11 (`g++` / MinGW GCC 6.3+) | Native Winsock2 REST server (`httplib.h`), JSON API (`json.hpp`) |
| **Data Storage** | Plain `.txt` Text Files in `data/` | **NO SQL, NO SQLite, NO MySQL, NO MongoDB, NO external database** |
| **Networking** | Winsock2 (`ws2_32.lib`) | REST API + Static Asset Delivery on port `8000` |
| **Platform** | Windows 11 / Windows 10 | Compiled with `g++` via `build.bat` |

---

## 3. All 11 Leave Categories

The system implements the 11 leave categories required by enterprise leave policies:

| # | Code | Leave Name | Default Quota | Max Consecutive | Eligibility | Description |
|---|---|---|---|---|---|---|
| 1 | **CL** | Casual Leave (CL) | 12 days | 3 days | All | Short-term leave for urgent personal affairs. |
| 2 | **SL** | Sick Leave (SL) | 10 days | 5 days | All | Medical leave for illness, doctor visits, recovery. |
| 3 | **EL** | Earned Leave (EL) | 15 days | 15 days | All | Paid annual vacation days accrued through service. |
| 4 | **PL** | Privilege Leave (PL) | 14 days | 10 days | Confirmed | Privilege time off for planned rest and recreation. |
| 5 | **ML** | Maternity Leave | 180 days | 180 days | Female | Statutory paid leave for childbirth and infant care. |
| 6 | **PL_PAT** | Paternity Leave | 15 days | 15 days | Male | Statutory leave for new fathers upon childbirth. |
| 7 | **SPL** | Special Leave | 5 days | 5 days | All | Granted for bereavement, weddings, or emergencies. |
| 8 | **CO** | Compensatory Off (CO) | 5 days | 2 days | All | Compensatory rest for working on holidays/weekends. |
| 9 | **STL** | Study Leave | 30 days | 30 days | Confirmed | Educational leave for certifications and research. |
| 10 | **HPL** | Half-Pay Leave | 20 days | 10 days | Confirmed | Half-pay medical leave upon exhausting sick leave. |
| 11 | **LWP** | Leave Without Pay (LWP) | 30 days | 30 days | All | Authorized unpaid leave when paid quotas are exhausted. |

*Note: All category quotas and rules are configurable in `data/leave_types.txt` and via the administrator portal.*

---

## 4. System Architecture

```
                    +----------------------------------------+
                    |           Web Browser Client           |
                    |   (HTML5 / CSS3 / Vanilla JavaScript)  |
                    +-------------------+--------------------+
                                        |
                            HTTP / REST | JSON (Port 8000)
                                        v
                    +----------------------------------------+
                    |           C++ Backend Server           |
                    |         (server.exe / Winsock2)        |
                    +----+------------------------------+----+
                         |                              |
            +------------v------------+    +------------v------------+
            |  Static Asset Delivery  |    |    REST Route Router    |
            |  (frontend/ & css/js/)  |    |     (/api/login, ...)   |
            +-------------------------+    +------------+------------+
                                                        |
                                           +------------v------------+
                                           |  Session & Auth Engine  |
                                           |  (Salted SHA-256 Auth)  |
                                           +------------+------------+
                                                        |
                                           +------------v------------+
                                           |    DataManager Layer    |
                                           |   (Thread-Safe Mutex)   |
                                           +------------+------------+
                                                        |
                                           +------------v------------+
                                           |      data/*.txt         |
                                           |  (Plain Text Storage)   |
                                           +-------------------------+
```

---

## 5. Plain Text File Database Architecture

All application state is persistently maintained inside human-readable, pipe-delimited (`|`) `.txt` files in `data/`:

| File Name | Record Structure (Pipe-Delimited) | Description |
|---|---|---|
| `data/employees.txt` | `employee_id\|name\|email\|password_hash\|department\|designation\|phone\|joining_date\|account_status` | Staff roster & credentials |
| `data/admins.txt` | `admin_id\|username\|password_hash\|name\|email` | Administrator accounts |
| `data/leave_types.txt` | `id\|code\|name\|description\|default_allowance\|max_consecutive_days\|eligibility\|requires_approval` | 11 Leave category rules |
| `data/leave_requests.txt` | `leave_id\|employee_id\|leave_type_id\|start_date\|end_date\|total_days\|is_half_day\|reason\|supporting_doc\|status\|admin_remark\|applied_at\|decision_at` | Application records & audits |
| `data/leave_balances.txt` | `balance_id\|employee_id\|leave_type_id\|allocated_days\|used_days\|remaining_days\|year` | Live employee quotas |
| `data/holidays.txt` | `holiday_id\|name\|date\|day_of_week\|description` | Company holiday calendar |
| `data/departments.txt` | `department_id\|name\|code\|description` | Company departments |
| `data/notifications.txt` | `notification_id\|employee_id\|title\|message\|type\|created_at\|is_read` | Activity alerts & notices |

---

## 6. User Roles & Functional Modules

### A. Employee Suite
1. **Dashboard Overview (`dashboard.html`)**:
   - Welcome banner with employee name, employee ID, and department.
   - Summary stat cards: Total Allocated Days, Available Balance Days, Pending, Approved, Rejected.
   - Live quota meters for all 11 leave categories with percentage used.
   - Upcoming holidays widget and recent applications table.
2. **Apply for Leave (`apply-leave.html`)**:
   - Dropdown with all 11 leave types with live remaining quota info.
   - Date pickers with automatic working day calculation (excluding Saturdays and Sundays).
   - Full-day vs Half-day toggle (0.5 day).
   - Validations: prevents end date before start date, prevents insufficient balance, prevents overlapping dates.
3. **Leave History & Cancellation (`leave-history.html`)**:
   - Filter by status tabs: All, Pending, Approved, Rejected, Cancelled.
   - Filter by category & search by keyword.
   - **Cancel Request**: Employees can cancel their own eligible `Pending` requests!
   - Details modal showing full application data and administrator remarks.
4. **Holiday Calendar (`calendar.html`)**:
   - Interactive monthly visual calendar highlighting holidays and personal leave periods.

### B. Administrator Suite
1. **Executive Dashboard (`admin-dashboard.html`)**:
   - Total staff headcount, total applications, pending backlog, approved, rejected.
   - Department leave volume distribution bar meters.
   - Quick review queue table.
2. **Employee Management (`employees.html`)**:
   - Searchable and filterable employee directory.
   - Add new employee with custom or auto-generated employee ID.
   - Edit employee designation, department, phone, and active/inactive status.
   - Delete employee with confirmation dialog.
3. **Leave Approvals Center (`approvals.html`)**:
   - Review pending queue with full reason and duration details.
   - **Approve**: Sets status to `Approved`, records admin remark, logs timestamp, and **deducts the leave balance** (prevents duplicate deductions).
   - **Reject**: Sets status to `Rejected`, requires a rejection justification, does NOT deduct balance.
4. **Reports & Analytics (`reports.html`)**:
   - Responsive Pure SVG monthly trend bar chart.
   - Leave category distribution bars.
   - Department-wise utilization table.
   - **1-Click Export to CSV** button (downloads formatted CSV for Microsoft Excel).

---

## 7. REST API Documentation

| Method | Endpoint | Description | Auth Required |
|---|---|---|---|
| `POST` | `/api/register` | Register new employee | Public |
| `POST` | `/api/login` | Employee authentication | Public |
| `POST` | `/api/admin/login` | Administrator authentication | Public |
| `POST` | `/api/logout` | Revoke active session token | Yes |
| `POST` | `/api/change-password` | Update current account password | Yes |
| `GET` | `/api/employee/dashboard` | Fetch employee summary KPIs & balances | Yes (Employee) |
| `GET` | `/api/employee/profile` | View employee profile | Yes (Employee) |
| `PUT` | `/api/employee/profile` | Update profile details | Yes (Employee) |
| `GET` | `/api/leave-types` | List all 11 categories with employee balances | Yes |
| `POST` | `/api/leaves/apply` | Submit leave application | Yes (Employee) |
| `GET` | `/api/leaves/my` | View personal leave requests | Yes (Employee) |
| `POST` | `/api/leaves/cancel` | Cancel eligible pending request | Yes (Employee) |
| `GET` | `/api/holidays` | Company holidays calendar | Yes |
| `GET` | `/api/notifications` | Notifications for current user | Yes |
| `POST` | `/api/notifications/read` | Mark notifications as read | Yes |
| `GET` | `/api/admin/dashboard` | Company-wide executive KPIs | Yes (Admin) |
| `GET` | `/api/admin/employees` | List and search all employees | Yes (Admin) |
| `POST` | `/api/admin/employees` | Add new employee record | Yes (Admin) |
| `PUT` | `/api/admin/employees` | Edit employee details or status | Yes (Admin) |
| `DELETE` | `/api/admin/employees` | Delete employee and balances | Yes (Admin) |
| `GET` | `/api/admin/leaves` | List all leave applications | Yes (Admin) |
| `PUT` | `/api/admin/leaves/status` | Approve or reject application with remark | Yes (Admin) |
| `GET` | `/api/admin/reports` | Analytics datasets & monthly trends | Yes (Admin) |

---

## 8. Pre-configured Demo Credentials

| Role | Portal URL | Username / Email | Password |
|---|---|---|---|
| **System Admin** | [http://localhost:8000/login.html#admin](http://localhost:8000/login.html#admin) | `admin` | `admin123` |
| **Demo Employee** | [http://localhost:8000/login.html](http://localhost:8000/login.html) | `john.doe@company.com` | `password123` |
| **Marketing Employee** | [http://localhost:8000/login.html](http://localhost:8000/login.html) | `jane.smith@company.com` | `password123` |

*(Tip: On `login.html`, click the **1-Click Demo Fillers** to instantly auto-fill credentials!)*

---

## 9. Build & Execution Guide

### Option A: Automatic 1-Click Launch (Recommended)
1. Open the project root folder in Windows Explorer:
   `c:\Users\arthg\OneDrive\Desktop\employee leave tracker\`
2. Double-click **`build.bat`**.
3. The script detects MinGW `g++`, compiles the backend, and starts the server on port `8000`.
4. Open your browser and go to: **[http://localhost:8000/](http://localhost:8000/)**

---

### Option B: Manual Terminal Execution
```powershell
cd "c:\Users\arthg\OneDrive\Desktop\employee leave tracker"

# 1. Compile with MinGW g++
& "D:\MINGW\bin\g++.exe" -std=c++11 -O2 backend/main.cpp backend/data_manager.cpp backend/auth.cpp backend/routes.cpp -Ibackend -o app_server.exe -lws2_32

# 2. Launch server on port 8000
.\app_server.exe 8000
```

---

## 10. Testing & Verification Guide

1. **Employee Sign In**: Login with `john.doe@company.com` / `password123`.
2. **Review Quotas**: Check the 11 leave categories on the dashboard (Casual, Sick, Earned, Privilege, Maternity, Paternity, Special, Comp-Off, Study, Half-Pay, LWP).
3. **Submit Leave Application**: Navigate to *Apply for Leave*, choose a category, toggle *Half-Day* or choose date range, enter reason, and submit.
4. **Inspect Text Files**: Open `data/leave_requests.txt` in Notepad to see the newly submitted line added to plain text storage.
5. **Admin Approval**: Login as `admin` / `admin123`, go to *Leave Approvals*, click *Review & Decide*, add an approval remark, and click *Approve*.
6. **Verify Balance Deduction**: Check `data/leave_balances.txt` or log back into the employee dashboard to see remaining quota deducted.
7. **Export to CSV**: In the Admin portal, go to *Reports & Analytics* and click *Export to CSV* to download the report spreadsheet.

---

&copy; 2026 Employee Leave Tracker Enterprise System. Submitted for final project evaluation.
