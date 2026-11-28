/**
 * Employee Leave Tracker - Administrator Management Suite
 * Pure Vanilla JavaScript (ES6+)
 */

let allEmployeesCache = [];
let allLeavesCache = [];
let allDepartmentsCache = [];
let leaveTypesCache = [];

document.addEventListener('DOMContentLoaded', async () => {
  if (!AuthState.isAuthenticated() || AuthState.getRole() !== 'admin') {
    return;
  }

  // Detect which admin page is active
  if (document.getElementById('adminDashboardStats')) {
    await initAdminDashboard();
  } else if (document.getElementById('employeesTableBody')) {
    await initEmployeesPage();
  } else if (document.getElementById('approvalsTableBody')) {
    await initApprovalsPage();
  } else if (document.getElementById('reportsMonthlyChart')) {
    await initReportsPage();
  } else if (document.getElementById('policiesTableBody')) {
    await initPoliciesPage();
  }
});

// ==========================================
// 1. ADMIN DASHBOARD
// ==========================================

async function initAdminDashboard() {
  try {
    const res = await apiRequest('/admin/dashboard');
    if (!res || !res.success) return;

    const { stats, pending_leaves } = res;

    // Stat KPI Cards
    const totalEmpEl = document.getElementById('statTotalEmployees');
    const totalReqEl = document.getElementById('statTotalRequests');
    const pendingReqEl = document.getElementById('statPendingApprovals');
    const approvedReqEl = document.getElementById('statApprovedRequests');
    const rejectedReqEl = document.getElementById('statRejectedRequests');

    if (totalEmpEl) totalEmpEl.textContent = stats.total_employees || 0;
    if (totalReqEl) totalReqEl.textContent = stats.total_requests || 0;
    if (pendingReqEl) pendingReqEl.textContent = stats.pending_requests || 0;
    if (approvedReqEl) approvedReqEl.textContent = stats.approved_requests || 0;
    if (rejectedReqEl) rejectedReqEl.textContent = stats.rejected_requests || 0;

    // Department Stats Widget
    const deptStatsEl = document.getElementById('deptStatsContainer');
    if (deptStatsEl && stats.department_stats) {
      if (stats.department_stats.length === 0) {
        deptStatsEl.innerHTML = '<p class="text-muted">No department data recorded.</p>';
      } else {
        const maxVal = Math.max(...stats.department_stats.map(d => d.count), 1);
        deptStatsEl.innerHTML = stats.department_stats.map(d => {
          const pct = Math.round((d.count / maxVal) * 100);
          return `
            <div style="margin-bottom: 0.85rem;">
              <div style="display: flex; justify-content: space-between; font-size: 0.85rem; font-weight: 600; margin-bottom: 4px;">
                <span>${d.department}</span>
                <span style="color: var(--text-muted); font-family: var(--font-mono);">${d.count} requests</span>
              </div>
              <div class="progress-track" style="height: 6px;">
                <div class="progress-bar-fill" style="width: ${pct}%;"></div>
              </div>
            </div>
          `;
        }).join('');
      }
    }

    // Pending Leaves Table
    const pendingTableBody = document.getElementById('adminPendingLeavesTableBody');
    if (pendingTableBody && pending_leaves) {
      if (pending_leaves.length === 0) {
        pendingTableBody.innerHTML = `
          <tr>
            <td colspan="6" style="text-align: center; color: var(--text-muted); padding: 2rem;">
              ✨ All caught up! No leave applications are currently pending review.
            </td>
          </tr>
        `;
      } else {
        pendingTableBody.innerHTML = pending_leaves.map(l => `
          <tr>
            <td>
              <div style="font-weight: 700;">${l.employee_name || l.employee_id}</div>
              <div style="font-size: 0.75rem; color: var(--text-muted);">${l.department || 'General'} • ID: ${l.employee_id}</div>
            </td>
            <td>
              <span class="badge" style="background: var(--primary-light); color: var(--primary);">${l.leave_code || 'LEAVE'}</span>
              <span style="font-weight: 600; margin-left: 0.35rem;">${l.leave_name}</span>
            </td>
            <td>
              <div>${formatDate(l.start_date)} — ${formatDate(l.end_date)}</div>
              <div style="font-size: 0.75rem; color: var(--text-muted);">${l.total_days} day(s) ${l.is_half_day ? '(Half-Day)' : ''}</div>
            </td>
            <td style="max-width: 200px; white-space: nowrap; overflow: hidden; text-overflow: ellipsis;">${l.reason || '—'}</td>
            <td>${formatStatusBadge(l.status)}</td>
            <td>
              <button class="btn btn-primary btn-sm" onclick="openApprovalModal(${l.leave_id})">Review & Decide</button>
            </td>
          </tr>
        `).join('');
      }
    }

  } catch (err) {
    showToast('Admin Error', err.message, 'error');
  }
}

// ==========================================
// 2. EMPLOYEES DIRECTORY (CRUD)
// ==========================================

async function initEmployeesPage() {
  const tableBody = document.getElementById('employeesTableBody');
  const searchInput = document.getElementById('employeeSearchInput');
  const deptFilterSelect = document.getElementById('employeeDeptFilter');
  const addEmpBtn = document.getElementById('addNewEmployeeBtn');

  async function loadEmployees() {
    try {
      const [resEmp, resDepts] = await Promise.all([
        apiRequest('/admin/employees'),
        apiRequest('/admin/departments')
      ]);

      allEmployeesCache = resEmp.data || [];
      allDepartmentsCache = resDepts.data || [];

      // Populate department filter
      if (deptFilterSelect && deptFilterSelect.options.length <= 1) {
        allDepartmentsCache.forEach(d => {
          const opt = document.createElement('option');
          opt.value = d.name;
          opt.textContent = d.name;
          deptFilterSelect.appendChild(opt);
        });
      }

      renderEmployeesTable();
    } catch (err) {
      showToast('Error', 'Could not load employee directory.', 'error');
    }
  }

  function renderEmployeesTable() {
    const q = (searchInput?.value || '').toLowerCase().trim();
    const dept = deptFilterSelect?.value || '';

    const filtered = allEmployeesCache.filter(e => {
      if (dept && e.department !== dept) return false;
      if (q) {
        const str = `${e.name} ${e.employee_id} ${e.email} ${e.designation}`.toLowerCase();
        if (!str.includes(q)) return false;
      }
      return true;
    });

    if (filtered.length === 0) {
      tableBody.innerHTML = `
        <tr>
          <td colspan="7" style="text-align: center; padding: 2.5rem; color: var(--text-muted);">
            No matching employees found in company records.
          </td>
        </tr>
      `;
      return;
    }

    tableBody.innerHTML = filtered.map(e => `
      <tr>
        <td>
          <span style="font-family: var(--font-mono); font-weight: 700; color: var(--primary);">${e.employee_id}</span>
        </td>
        <td>
          <div style="font-weight: 700; color: var(--text-main);">${e.name}</div>
          <div style="font-size: 0.75rem; color: var(--text-muted);">${e.email}</div>
        </td>
        <td>${e.department}</td>
        <td>${e.designation}</td>
        <td>${e.phone || '—'}</td>
        <td>
          <span class="badge ${e.account_status === 'Active' ? 'badge-approved' : 'badge-rejected'}">
            ${e.account_status || 'Active'}
          </span>
        </td>
        <td>
          <div style="display: flex; gap: 0.35rem;">
            <button class="btn btn-secondary btn-sm" onclick="openEmployeeBalancesModal('${e.employee_id}')" title="Adjust Leave Allocations & Balances">
              <svg width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" style="vertical-align: middle; margin-right: 2px;"><rect x="3" y="4" width="18" height="18" rx="2" ry="2"/><line x1="16" y1="2" x2="16" y2="6"/><line x1="8" y1="2" x2="8" y2="6"/><line x1="3" y1="10" x2="21" y2="10"/></svg>
              Quotas
            </button>
            <button class="btn btn-secondary btn-sm" onclick="openEditEmployeeModal('${e.employee_id}')">Edit</button>
            <button class="btn btn-danger btn-sm" onclick="deleteEmployeeConfirm('${e.employee_id}', '${e.name}')">Delete</button>
          </div>
        </td>
      </tr>
    `).join('');
  }

  if (searchInput) searchInput.addEventListener('input', renderEmployeesTable);
  if (deptFilterSelect) deptFilterSelect.addEventListener('change', renderEmployeesTable);

  if (addEmpBtn) {
    addEmpBtn.addEventListener('click', () => {
      const deptOptions = allDepartmentsCache.map(d => `<option value="${d.name}">${d.name}</option>`).join('');

      openModal('Register & Onboard New Employee', `
        <form id="addEmployeeModalForm">
          <div style="font-size: 0.8125rem; color: var(--text-muted); margin-bottom: 1.25rem; padding: 0.75rem 1rem; background: var(--bg-app); border-radius: var(--radius-md); border: 1px solid var(--border-color);">
            🔒 <strong>Controlled Employee Registration:</strong> Fill in the employee's details to register their account and issue initial login credentials. Annual quotas for all 11 leave categories will be provisioned automatically.
          </div>
          <div class="form-row">
            <div class="form-group">
              <label class="form-label">Employee ID (Optional, Auto-generated if blank)</label>
              <input type="text" id="addEmpId" class="form-control" placeholder="e.g. EMP004">
            </div>
            <div class="form-group">
              <label class="form-label required">Full Name</label>
              <input type="text" id="addEmpName" class="form-control" required placeholder="John Smith">
            </div>
          </div>

          <div class="form-row">
            <div class="form-group">
              <label class="form-label required">Work Email</label>
              <input type="email" id="addEmpEmail" class="form-control" required placeholder="john.smith@company.com">
            </div>
            <div class="form-group">
              <label class="form-label required">Password</label>
              <input type="password" id="addEmpPassword" class="form-control" required value="password123">
            </div>
          </div>

          <div class="form-row">
            <div class="form-group">
              <label class="form-label required">Department</label>
              <select id="addEmpDept" class="form-control" required>
                ${deptOptions || '<option value="Engineering">Engineering</option><option value="Marketing">Marketing</option>'}
              </select>
            </div>
            <div class="form-group">
              <label class="form-label required">Designation</label>
              <input type="text" id="addEmpDesignation" class="form-control" required placeholder="Specialist">
            </div>
          </div>

          <div class="form-row">
            <div class="form-group">
              <label class="form-label">Phone Number</label>
              <input type="text" id="addEmpPhone" class="form-control" placeholder="+1 (555) 000-0000">
            </div>
            <div class="form-group">
              <label class="form-label">Joining Date</label>
              <input type="date" id="addEmpJoining" class="form-control" value="2026-01-01">
            </div>
          </div>
        </form>
      `, `
        <button class="btn btn-secondary" onclick="closeModal()">Cancel</button>
        <button class="btn btn-primary" id="saveAddEmployeeBtn">Register & Provision Employee</button>
      `);

      document.getElementById('saveAddEmployeeBtn')?.addEventListener('click', async () => {
        const name = document.getElementById('addEmpName').value.trim();
        const email = document.getElementById('addEmpEmail').value.trim();
        const password = document.getElementById('addEmpPassword').value;
        const dept = document.getElementById('addEmpDept').value;
        const desig = document.getElementById('addEmpDesignation').value.trim();
        const phone = document.getElementById('addEmpPhone').value.trim();
        const joining = document.getElementById('addEmpJoining').value;
        const customId = document.getElementById('addEmpId').value.trim();

        if (!name || !email || !password || !dept || !desig) {
          showToast('Required', 'Please complete all required fields.', 'error');
          return;
        }

        try {
          await apiRequest('/admin/employees', {
            method: 'POST',
            body: {
              employee_id: customId,
              name, email, password, department: dept, designation: desig,
              phone, joining_date: joining
            }
          });
          showToast('Success', 'Employee created and leave balances allocated.', 'success');
          closeModal();
          loadEmployees();
        } catch (err) {
          showToast('Failed', err.message, 'error');
        }
      });
    });
  }

  await loadEmployees();
}

window.openEditEmployeeModal = function(empId) {
  const emp = allEmployeesCache.find(e => e.employee_id === empId);
  if (!emp) return;

  const deptOptions = allDepartmentsCache.map(d =>
    `<option value="${d.name}" ${d.name === emp.department ? 'selected' : ''}>${d.name}</option>`
  ).join('');

  openModal(`Edit Employee: ${emp.name} (${emp.employee_id})`, `
    <form id="editEmployeeModalForm">
      <div class="form-row">
        <div class="form-group">
          <label class="form-label required">Full Name</label>
          <input type="text" id="editEmpName" class="form-control" value="${emp.name}" required>
        </div>
        <div class="form-group">
          <label class="form-label">Work Email (Read Only)</label>
          <input type="email" class="form-control" value="${emp.email}" disabled>
        </div>
      </div>

      <div class="form-row">
        <div class="form-group">
          <label class="form-label required">Department</label>
          <select id="editEmpDept" class="form-control" required>
            ${deptOptions}
          </select>
        </div>
        <div class="form-group">
          <label class="form-label required">Designation</label>
          <input type="text" id="editEmpDesignation" class="form-control" value="${emp.designation}" required>
        </div>
      </div>

      <div class="form-row">
        <div class="form-group">
          <label class="form-label">Phone</label>
          <input type="text" id="editEmpPhone" class="form-control" value="${emp.phone || ''}">
        </div>
        <div class="form-group">
          <label class="form-label required">Account Status</label>
          <select id="editEmpStatus" class="form-control">
            <option value="Active" ${emp.account_status === 'Active' ? 'selected' : ''}>Active</option>
            <option value="Inactive" ${emp.account_status === 'Inactive' ? 'selected' : ''}>Inactive (Deactivated)</option>
          </select>
        </div>
      </div>

      <div class="form-group">
        <label class="form-label">Reset Password (Leave blank to keep current)</label>
        <input type="password" id="editEmpPassword" class="form-control" placeholder="Enter new password if resetting">
      </div>
    </form>
  `, `
    <button class="btn btn-secondary" onclick="closeModal()">Cancel</button>
    <button class="btn btn-primary" id="saveEditEmployeeBtn">Save Changes</button>
  `);

  document.getElementById('saveEditEmployeeBtn')?.addEventListener('click', async () => {
    const name = document.getElementById('editEmpName').value.trim();
    const dept = document.getElementById('editEmpDept').value;
    const desig = document.getElementById('editEmpDesignation').value.trim();
    const phone = document.getElementById('editEmpPhone').value.trim();
    const status = document.getElementById('editEmpStatus').value;
    const pwd = document.getElementById('editEmpPassword').value;

    try {
      await apiRequest('/admin/employees', {
        method: 'PUT',
        body: {
          employee_id: empId,
          name, department: dept, designation: desig,
          phone, account_status: status, password: pwd
        }
      });
      showToast('Updated', 'Employee record updated.', 'success');
      closeModal();
      location.reload();
    } catch (err) {
      showToast('Failed', err.message, 'error');
    }
  });
};

window.deleteEmployeeConfirm = function(empId, empName) {
  if (!confirm(`Are you sure you want to permanently delete employee "${empName}" (${empId})?\n\nThis will remove their account and leave quotas.`)) {
    return;
  }

  apiRequest(`/admin/employees?id=${encodeURIComponent(empId)}`, { method: 'DELETE' })
    .then(() => {
      showToast('Deleted', `Employee ${empName} has been removed.`, 'success');
      location.reload();
    })
    .catch(err => {
      showToast('Delete Failed', err.message, 'error');
    });
};

window.openEmployeeBalancesModal = async function(empId) {
  try {
    const res = await apiRequest(`/admin/employee-balances?employee_id=${encodeURIComponent(empId)}`);
    if (!res || !res.success) {
      showToast('Error', 'Failed to retrieve employee balances.', 'error');
      return;
    }

    const emp = res.employee;
    const balances = res.data || [];

    const rowsHtml = balances.map(b => {
      return `
        <tr>
          <td>
            <div style="display: flex; align-items: center; gap: 0.5rem;">
              <span class="badge" style="background: var(--primary-light); color: var(--primary); font-family: var(--font-mono); font-weight: 700;">${b.leave_code}</span>
              <div>
                <div style="font-weight: 600; color: var(--text-main); font-size: 0.85rem;">${b.leave_name}</div>
              </div>
            </div>
          </td>
          <td style="text-align: center;">
            <input type="number" step="0.5" min="0" max="365" 
                   class="form-control emp-balance-allocated" 
                   data-type-id="${b.leave_type_id}" 
                   value="${b.allocated_days}" 
                   style="width: 100px; text-align: center; margin: 0 auto; padding: 0.35rem 0.5rem; font-weight: 600;">
          </td>
          <td style="text-align: center; font-weight: 600; color: var(--text-muted); font-size: 0.9rem;">
            ${b.used_days}
          </td>
          <td style="text-align: center;">
            <input type="number" step="0.5" min="0" max="365" 
                   class="form-control emp-balance-remaining" 
                   data-type-id="${b.leave_type_id}" 
                   value="${b.remaining_days}" 
                   style="width: 100px; text-align: center; margin: 0 auto; padding: 0.35rem 0.5rem; font-weight: 600; color: var(--primary);">
          </td>
        </tr>
      `;
    }).join('');

    const modalBody = `
      <div style="margin-bottom: 1.25rem; padding: 0.85rem 1.25rem; background: var(--bg-app); border-radius: var(--radius-md); border: 1px solid var(--border-color); display: flex; justify-content: space-between; align-items: center; flex-wrap: wrap; gap: 0.75rem;">
        <div>
          <span style="font-weight: 700; color: var(--text-main); font-size: 1.05rem;">${emp.name}</span>
          <span style="color: var(--text-muted); font-size: 0.85rem; margin-left: 0.5rem;">ID: <strong style="font-family: var(--font-mono); color: var(--primary);">${emp.employee_id}</strong></span>
        </div>
        <div style="font-size: 0.85rem; color: var(--text-muted);">
          Dept: <strong style="color: var(--text-main);">${emp.department}</strong> | Role: <strong style="color: var(--text-main);">${emp.designation}</strong>
        </div>
      </div>

      <div style="font-size: 0.8125rem; color: var(--text-muted); margin-bottom: 1rem; line-height: 1.4;">
        Adjust annual allocated leaves or current remaining balances for each category below. Changes persist directly into the text records.
      </div>

      <div class="table-responsive" style="max-height: 420px; overflow-y: auto; border: 1px solid var(--border-color); border-radius: var(--radius-md);">
        <table class="data-table" style="margin-bottom: 0;">
          <thead>
            <tr>
              <th>Leave Category</th>
              <th style="width: 140px; text-align: center;">Allocated Quota</th>
              <th style="width: 90px; text-align: center;">Used</th>
              <th style="width: 140px; text-align: center;">Remaining Quota</th>
            </tr>
          </thead>
          <tbody>
            ${rowsHtml}
          </tbody>
        </table>
      </div>
    `;

    const modalFooter = `
      <button class="btn btn-secondary" onclick="closeModal()">Cancel</button>
      <button class="btn btn-primary" id="saveEmployeeBalancesBtn">
        <svg width="15" height="15" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" style="vertical-align: middle; margin-right: 4px;"><polyline points="20 6 9 17 4 12"/></svg>
        Save Leave Quotas
      </button>
    `;

    openModal(`Manage Leave Quotas: ${emp.name}`, modalBody, modalFooter, true);

    document.getElementById('saveEmployeeBalancesBtn')?.addEventListener('click', async () => {
      const updatedBalances = [];
      document.querySelectorAll('.emp-balance-allocated').forEach(input => {
        const typeId = parseInt(input.getAttribute('data-type-id'), 10);
        const allocated = parseFloat(input.value) || 0.0;
        const remInput = document.querySelector(`.emp-balance-remaining[data-type-id="${typeId}"]`);
        const remaining = remInput ? (parseFloat(remInput.value) || 0.0) : allocated;
        updatedBalances.push({
          leave_type_id: typeId,
          allocated_days: allocated,
          remaining_days: remaining
        });
      });

      try {
        const saveRes = await apiRequest('/admin/employee-balances', {
          method: 'PUT',
          body: {
            employee_id: empId,
            balances: updatedBalances
          }
        });

        if (saveRes && saveRes.success) {
          showToast('Quotas Updated', `Leave allowances updated for ${emp.name}.`, 'success');
          closeModal();
        } else {
          showToast('Failed', saveRes ? saveRes.error : 'Could not update balances.', 'error');
        }
      } catch (err) {
        showToast('Save Error', err.message, 'error');
      }
    });

  } catch (err) {
    showToast('Load Error', err.message, 'error');
  }
};

// ==========================================
// 3. APPROVALS WORKFLOW PAGE
// ==========================================

async function initApprovalsPage() {
  const tableBody = document.getElementById('approvalsTableBody');
  const searchInput = document.getElementById('approvalsSearchInput');
  const statusFilterSelect = document.getElementById('approvalsStatusFilter');

  async function loadApprovals() {
    try {
      const res = await apiRequest('/admin/leaves');
      allLeavesCache = res.data || [];
      renderApprovalsTable();
    } catch (err) {
      showToast('Error', 'Could not load leave approval list.', 'error');
    }
  }

  function renderApprovalsTable() {
    const q = (searchInput?.value || '').toLowerCase().trim();
    const statusVal = statusFilterSelect?.value || '';

    const filtered = allLeavesCache.filter(item => {
      if (statusVal && item.status !== statusVal) return false;
      if (q) {
        const str = `${item.employee_name} ${item.employee_id} ${item.department} ${item.leave_name} ${item.reason}`.toLowerCase();
        if (!str.includes(q)) return false;
      }
      return true;
    });

    if (filtered.length === 0) {
      tableBody.innerHTML = `
        <tr>
          <td colspan="7" style="text-align: center; padding: 2.5rem; color: var(--text-muted);">
            No matching leave requests in this view.
          </td>
        </tr>
      `;
      return;
    }

    tableBody.innerHTML = filtered.map(l => `
      <tr>
        <td>
          <div style="font-weight: 700; color: var(--text-main);">${l.employee_name || l.employee_id}</div>
          <div style="font-size: 0.75rem; color: var(--text-muted);">${l.department} • ID: ${l.employee_id}</div>
        </td>
        <td>
          <span class="badge" style="background: var(--primary-light); color: var(--primary);">${l.leave_code || 'LEAVE'}</span>
          <span style="font-weight: 600; margin-left: 0.35rem;">${l.leave_name}</span>
        </td>
        <td>
          <div>${formatDate(l.start_date)} to ${formatDate(l.end_date)}</div>
          <div style="font-size: 0.75rem; color: var(--text-muted); font-family: var(--font-mono);">${l.total_days} day(s) ${l.is_half_day ? '(Half-Day)' : ''}</div>
        </td>
        <td style="max-width: 200px; white-space: nowrap; overflow: hidden; text-overflow: ellipsis;" title="${l.reason}">${l.reason}</td>
        <td>${formatStatusBadge(l.status)}</td>
        <td style="font-size: 0.8rem; color: var(--text-muted);">
          ${l.admin_remark ? `<span style="color: var(--primary); font-weight: 500;">${l.admin_remark}</span>` : '—'}
        </td>
        <td>
          <button class="btn btn-primary btn-sm" onclick="openApprovalModal(${l.leave_id})">Action</button>
        </td>
      </tr>
    `).join('');
  }

  if (searchInput) searchInput.addEventListener('input', renderApprovalsTable);
  if (statusFilterSelect) statusFilterSelect.addEventListener('change', renderApprovalsTable);

  // Status Tab Chips
  document.querySelectorAll('.approval-tab-chip').forEach(chip => {
    chip.addEventListener('click', () => {
      document.querySelectorAll('.approval-tab-chip').forEach(c => c.classList.remove('active'));
      chip.classList.add('active');
      if (statusFilterSelect) {
        statusFilterSelect.value = chip.getAttribute('data-status') || '';
      }
      renderApprovalsTable();
    });
  });

  await loadApprovals();
}

window.openApprovalModal = function(leaveId) {
  const req = allLeavesCache.find(l => l.leave_id === leaveId);
  if (!req) return;

  openModal(`Review Leave Request #${req.leave_id}`, `
    <div style="display: flex; flex-direction: column; gap: 1rem;">
      <div style="display: flex; justify-content: space-between; align-items: center; border-bottom: 1px solid var(--border-color); padding-bottom: 0.75rem;">
        <div>
          <div style="font-size: 1.1rem; font-weight: 700;">${req.employee_name} (${req.employee_id})</div>
          <div style="font-size: 0.8rem; color: var(--text-muted);">${req.department} • ${req.leave_name} (${req.leave_code})</div>
        </div>
        <div>${formatStatusBadge(req.status)}</div>
      </div>

      <div style="display: grid; grid-template-columns: 1fr 1fr; gap: 1rem;">
        <div>
          <div style="font-size: 0.75rem; color: var(--text-muted);">Dates Requested</div>
          <div style="font-weight: 600;">${formatDate(req.start_date)} to ${formatDate(req.end_date)}</div>
        </div>
        <div>
          <div style="font-size: 0.75rem; color: var(--text-muted);">Duration to Deduct</div>
          <div style="font-weight: 700; color: var(--primary);">${req.total_days} Day(s) ${req.is_half_day ? '(Half-Day: 0.5)' : ''}</div>
        </div>
      </div>

      <div>
        <div style="font-size: 0.75rem; color: var(--text-muted);">Employee's Stated Reason</div>
        <div style="background: var(--bg-app); padding: 0.75rem; border-radius: var(--radius-md); font-size: 0.875rem; margin-top: 0.25rem;">
          ${req.reason || 'None stated.'}
        </div>
      </div>

      ${req.supporting_doc ? `
        <div>
          <div style="font-size: 0.75rem; color: var(--text-muted);">Supporting Document Info</div>
          <div style="font-size: 0.85rem; font-family: var(--font-mono); color: var(--primary);">📄 ${req.supporting_doc}</div>
        </div>
      ` : ''}

      <div class="form-group" style="margin-top: 0.5rem;">
        <label class="form-label required">Administrator Decision Remark / Reason</label>
        <textarea id="decisionRemark" class="form-control" placeholder="Enter remarks (Mandatory for rejection)...">${req.admin_remark || ''}</textarea>
        <div class="form-hint">Remark will be displayed to the employee and logged in the decision audit trail.</div>
      </div>
    </div>
  `, `
    <button class="btn btn-secondary btn-sm" onclick="closeModal()">Cancel</button>
    <button class="btn btn-danger btn-sm" onclick="processDecision(${req.leave_id}, 'Rejected')">Reject Application</button>
    <button class="btn btn-success btn-sm" onclick="processDecision(${req.leave_id}, 'Approved')">Approve & Deduct Quota</button>
  `);
};

window.processDecision = async function(leaveId, status) {
  const remark = document.getElementById('decisionRemark')?.value.trim() || '';

  if (status === 'Rejected' && !remark) {
    showToast('Remark Required', 'Please provide a reason when rejecting a leave request.', 'warning');
    return;
  }

  try {
    await apiRequest('/admin/leaves/status', {
      method: 'PUT',
      body: {
        leave_id: leaveId,
        status: status,
        admin_remark: remark
      }
    });

    showToast('Success', `Leave request #${leaveId} has been ${status}.`, 'success');
    closeModal();
    setTimeout(() => { location.reload(); }, 600);
  } catch (err) {
    showToast('Decision Error', err.message, 'error');
  }
};

// ==========================================
// 4. REPORTS & ANALYTICS
// ==========================================

async function initReportsPage() {
  try {
    const res = await apiRequest('/admin/reports');
    if (!res || !res.success) return;

    const { metrics, monthly_trends, category_breakdown } = res.data;

    // Monthly Trends Bar Chart (Pure Responsive SVG)
    const monthlyContainer = document.getElementById('reportsMonthlyChart');
    if (monthlyContainer && monthly_trends) {
      if (monthly_trends.length === 0) {
        monthlyContainer.innerHTML = '<p class="text-muted" style="text-align: center; padding: 2rem;">No monthly trend data available.</p>';
      } else {
        const maxVal = Math.max(...monthly_trends.map(m => m.count), 1);
        const chartHeight = 160;
        const barWidth = 44;
        const gap = 24;
        const totalW = monthly_trends.length * (barWidth + gap);

        let svgBars = '';
        monthly_trends.forEach((m, idx) => {
          const x = idx * (barWidth + gap) + 10;
          const h = Math.round((m.count / maxVal) * 120);
          const y = chartHeight - h - 30;

          svgBars += `
            <g>
              <rect x="${x}" y="${y}" width="${barWidth}" height="${h}" rx="6" fill="url(#primaryGrad)" />
              <text x="${x + barWidth / 2}" y="${y - 8}" text-anchor="middle" font-size="11" font-weight="700" fill="currentColor">${m.count}</text>
              <text x="${x + barWidth / 2}" y="${chartHeight - 10}" text-anchor="middle" font-size="10" fill="#64748b">${m.month}</text>
            </g>
          `;
        });

        monthlyContainer.innerHTML = `
          <svg viewBox="0 0 ${Math.max(totalW + 20, 360)} ${chartHeight}" style="width: 100%; height: 200px;">
            <defs>
              <linearGradient id="primaryGrad" x1="0" y1="0" x2="0" y2="1">
                <stop offset="0%" stop-color="#6366f1"/>
                <stop offset="100%" stop-color="#4f46e5"/>
              </linearGradient>
            </defs>
            ${svgBars}
          </svg>
        `;
      }
    }

    // Category Distribution Bars
    const catContainer = document.getElementById('reportsCategoryContainer');
    if (catContainer && category_breakdown) {
      const maxC = Math.max(...category_breakdown.map(c => c.count), 1);
      catContainer.innerHTML = category_breakdown.map(c => {
        const pct = Math.round((c.count / maxC) * 100);
        return `
          <div style="margin-bottom: 0.85rem;">
            <div style="display: flex; justify-content: space-between; font-size: 0.85rem; font-weight: 600; margin-bottom: 4px;">
              <span>${c.category}</span>
              <span style="font-family: var(--font-mono); color: var(--text-muted);">${c.count} applications</span>
            </div>
            <div class="progress-track" style="height: 8px;">
              <div class="progress-bar-fill" style="width: ${pct}%;"></div>
            </div>
          </div>
        `;
      }).join('');
    }

    // Department Stats Table
    const deptTableBody = document.getElementById('reportsDeptTableBody');
    if (deptTableBody && metrics.department_stats) {
      deptTableBody.innerHTML = metrics.department_stats.map(d => `
        <tr>
          <td style="font-weight: 600;">${d.department}</td>
          <td><span style="font-family: var(--font-mono); font-weight: 700;">${d.count}</span> applications</td>
          <td>
            <div class="progress-track" style="height: 6px; width: 140px;">
              <div class="progress-bar-fill" style="width: ${Math.min(100, d.count * 15)}%;"></div>
            </div>
          </td>
        </tr>
      `).join('');
    }

    // Setup 1-Click CSV Export
    const csvBtn = document.getElementById('exportCsvBtn');
    if (csvBtn) {
      csvBtn.addEventListener('click', async () => {
        try {
          const resLeaves = await apiRequest('/admin/leaves');
          const data = resLeaves.data || [];

          if (data.length === 0) {
            showToast('Export', 'No leave records to export.', 'info');
            return;
          }

          let csv = 'Leave ID,Employee ID,Employee Name,Department,Category,Start Date,End Date,Days,Status,Admin Remark,Applied Date,Decision Date\n';
          data.forEach(r => {
            const clean = str => `"${(str || '').toString().replace(/"/g, '""')}"`;
            csv += `${r.leave_id},${clean(r.employee_id)},${clean(r.employee_name)},${clean(r.department)},${clean(r.leave_name)},${r.start_date},${r.end_date},${r.total_days},${clean(r.status)},${clean(r.admin_remark)},${clean(r.applied_at)},${clean(r.decision_at)}\n`;
          });

          const blob = new Blob([csv], { type: 'text/csv;charset=utf-8;' });
          const url = URL.createObjectURL(blob);
          const a = document.createElement('a');
          a.href = url;
          a.download = `Employee Leave Tracker_Report_${new Date().toISOString().split('T')[0]}.csv`;
          document.body.appendChild(a);
          a.click();
          document.body.removeChild(a);
          URL.revokeObjectURL(url);
          showToast('Success', 'CSV report downloaded successfully.', 'success');
        } catch (err) {
          showToast('Export Failed', err.message, 'error');
        }
      });
    }

  } catch (err) {
    showToast('Reports Error', err.message, 'error');
  }
}

// ==========================================
// 5. LEAVE POLICIES & QUOTAS MANAGEMENT
// ==========================================

async function initPoliciesPage() {
  const tableBody = document.getElementById('policiesTableBody');
  const searchInput = document.getElementById('policySearchInput');

  try {
    const res = await apiRequest('/admin/leave-types');
    if (!res || !res.success) {
      if (tableBody) tableBody.innerHTML = '<tr><td colspan="6" style="text-align: center; color: var(--danger);">Failed to load leave policies.</td></tr>';
      return;
    }

    leaveTypesCache = res.data || [];

    // Update KPI counters
    const kpiTotal = document.getElementById('kpiTotalCategories');
    const kpiPaid = document.getElementById('kpiStandardPaid');
    const kpiSpecial = document.getElementById('kpiSpecialTypes');

    if (kpiTotal) kpiTotal.textContent = leaveTypesCache.length;
    if (kpiPaid) kpiPaid.textContent = leaveTypesCache.filter(t => t.id !== 11 && t.id !== 10).length; // LWP & Half-pay
    if (kpiSpecial) kpiSpecial.textContent = leaveTypesCache.filter(t => t.id === 11 || t.id === 10).length;

    function renderPoliciesTable() {
      const q = (searchInput?.value || '').toLowerCase().trim();
      const filtered = leaveTypesCache.filter(t => {
        if (!q) return true;
        const str = `${t.name} ${t.code} ${t.description} ${t.eligibility}`.toLowerCase();
        return str.includes(q);
      });

      if (filtered.length === 0) {
        tableBody.innerHTML = `
          <tr>
            <td colspan="6" style="text-align: center; padding: 2.5rem; color: var(--text-muted);">
              No matching leave policies found.
            </td>
          </tr>
        `;
        return;
      }

      tableBody.innerHTML = filtered.map(t => `
        <tr>
          <td>
            <span class="badge" style="background: var(--primary-light); color: var(--primary); font-family: var(--font-mono); font-weight: 700; font-size: 0.85rem;">
              ${t.code}
            </span>
          </td>
          <td>
            <div style="font-weight: 700; color: var(--text-main); font-size: 0.95rem;">${t.name}</div>
            <div style="font-size: 0.775rem; color: var(--text-muted); margin-top: 3px; max-width: 380px;">${t.description || 'Standard corporate leave quota.'}</div>
            <div style="font-size: 0.725rem; color: var(--primary); margin-top: 4px;">Eligibility: <strong>${t.eligibility || 'All Employees'}</strong></div>
          </td>
          <td style="text-align: center;">
            <span style="font-size: 1.15rem; font-weight: 700; font-family: var(--font-mono); color: var(--primary);">${t.default_allowance}</span>
            <span style="font-size: 0.75rem; color: var(--text-muted);"> days/yr</span>
          </td>
          <td style="text-align: center;">
            <span style="font-size: 0.95rem; font-weight: 600;">${t.max_consecutive_days}</span>
            <span style="font-size: 0.75rem; color: var(--text-muted);"> max days</span>
          </td>
          <td style="text-align: center;">
            <span class="badge ${t.requires_approval ? 'badge-approved' : 'badge-pending'}">
              ${t.requires_approval ? 'Required' : 'Auto'}
            </span>
          </td>
          <td style="text-align: center;">
            <button class="btn btn-primary btn-sm" onclick="openEditPolicyModal(${t.id})">
              <svg width="13" height="13" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" style="vertical-align: middle; margin-right: 3px;"><path d="M12 20h9"/><path d="M16.5 3.5a2.121 2.121 0 0 1 3 3L7 19l-4 1 1-4L16.5 3.5z"/></svg>
              Edit Quota
            </button>
          </td>
        </tr>
      `).join('');
    }

    if (searchInput) searchInput.addEventListener('input', renderPoliciesTable);
    renderPoliciesTable();

  } catch (err) {
    if (tableBody) tableBody.innerHTML = `<tr><td colspan="6" style="text-align: center; color: var(--danger);">Error loading leave policies: ${err.message}</td></tr>`;
  }
}

window.openEditPolicyModal = function(typeId) {
  const lt = leaveTypesCache.find(t => t.id === typeId);
  if (!lt) return;

  const modalBody = `
    <form id="editPolicyModalForm">
      <div style="margin-bottom: 1.25rem; padding: 0.75rem 1rem; background: var(--bg-app); border-radius: var(--radius-md); border: 1px solid var(--border-color); display: flex; align-items: center; justify-content: space-between;">
        <div>
          <span class="badge" style="background: var(--primary-light); color: var(--primary); font-family: var(--font-mono); font-weight: 700; margin-right: 0.5rem;">${lt.code}</span>
          <strong style="color: var(--text-main); font-size: 1rem;">${lt.name}</strong>
        </div>
        <span style="font-size: 0.75rem; color: var(--text-muted);">Category ID: ${lt.id}</span>
      </div>

      <div class="form-row">
        <div class="form-group">
          <label class="form-label required">Default Annual Allowance (Days)</label>
          <input type="number" id="policyDefaultAllowance" class="form-control" step="0.5" min="0" max="365" value="${lt.default_allowance}" required>
          <div style="font-size: 0.725rem; color: var(--text-muted); margin-top: 3px;">Allocated per employee per calendar year</div>
        </div>
        <div class="form-group">
          <label class="form-label required">Max Consecutive Days Allowed</label>
          <input type="number" id="policyMaxConsecutive" class="form-control" min="1" max="365" value="${lt.max_consecutive_days}" required>
          <div style="font-size: 0.725rem; color: var(--text-muted); margin-top: 3px;">Maximum days allowed in a single leave request</div>
        </div>
      </div>

      <div class="form-row">
        <div class="form-group">
          <label class="form-label required">Approval Workflow Requirement</label>
          <select id="policyRequiresApproval" class="form-control">
            <option value="1" ${lt.requires_approval ? 'selected' : ''}>Manager / Admin Approval Required</option>
            <option value="0" ${!lt.requires_approval ? 'selected' : ''}>Pre-Approved / Auto-Granted</option>
          </select>
        </div>
        <div class="form-group">
          <label class="form-label required">Eligibility Rules</label>
          <input type="text" id="policyEligibility" class="form-control" value="${lt.eligibility || 'All Employees'}" required placeholder="e.g. All Employees, Female Employees, etc.">
        </div>
      </div>

      <div class="form-group">
        <label class="form-label">Policy Guidelines & Description</label>
        <textarea id="policyDescription" class="form-control" rows="3">${lt.description || ''}</textarea>
      </div>

      <!-- Sync with existing employees checkbox -->
      <div style="background: var(--primary-light); padding: 1rem; border-radius: var(--radius-md); border: 1px solid rgba(99, 102, 241, 0.25); margin-top: 1rem;">
        <label style="display: flex; align-items: flex-start; gap: 0.75rem; cursor: pointer; margin-bottom: 0;">
          <input type="checkbox" id="policySyncEmployees" style="margin-top: 4px; width: 18px; height: 18px; accent-color: var(--primary);">
          <div>
            <div style="font-weight: 700; color: var(--primary); font-size: 0.9rem;">
              Apply new quota to all existing active employees
            </div>
            <div style="font-size: 0.775rem; color: var(--text-muted); margin-top: 3px; line-height: 1.4;">
              If checked, immediately updates the allocated and remaining leave balances for <strong>${lt.name}</strong> for all existing staff in the database records. If unchecked, changes only apply to newly registered employees.
            </div>
          </div>
        </label>
      </div>
    </form>
  `;

  const modalFooter = `
    <button class="btn btn-secondary" onclick="closeModal()">Cancel</button>
    <button class="btn btn-primary" id="savePolicyChangesBtn">
      <svg width="15" height="15" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" style="vertical-align: middle; margin-right: 4px;"><polyline points="20 6 9 17 4 12"/></svg>
      Save Policy Changes
    </button>
  `;

  openModal(`Configure Policy: ${lt.name}`, modalBody, modalFooter, false);

  document.getElementById('savePolicyChangesBtn')?.addEventListener('click', async () => {
    const defaultAllowance = parseFloat(document.getElementById('policyDefaultAllowance').value);
    const maxConsecutive = parseInt(document.getElementById('policyMaxConsecutive').value, 10);
    const reqApproval = parseInt(document.getElementById('policyRequiresApproval').value, 10);
    const eligibility = document.getElementById('policyEligibility').value.trim();
    const description = document.getElementById('policyDescription').value.trim();
    const syncEmployees = document.getElementById('policySyncEmployees').checked;

    if (isNaN(defaultAllowance) || defaultAllowance < 0) {
      showToast('Validation Error', 'Please enter a valid allowance number.', 'error');
      return;
    }
    if (isNaN(maxConsecutive) || maxConsecutive < 1) {
      showToast('Validation Error', 'Max consecutive days must be at least 1.', 'error');
      return;
    }

    try {
      const updateRes = await apiRequest('/admin/leave-types', {
        method: 'PUT',
        body: {
          id: lt.id,
          name: lt.name,
          default_allowance: defaultAllowance,
          max_consecutive_days: maxConsecutive,
          requires_approval: reqApproval,
          eligibility: eligibility,
          description: description,
          sync_employees: syncEmployees
        }
      });

      if (updateRes && updateRes.success) {
        showToast('Policy Saved', updateRes.message || 'Leave policy updated successfully.', 'success');
        closeModal();
        await initPoliciesPage();
      } else {
        showToast('Error', updateRes ? updateRes.error : 'Failed to update policy.', 'error');
      }
    } catch (err) {
      showToast('Update Failed', err.message, 'error');
    }
  });
};
