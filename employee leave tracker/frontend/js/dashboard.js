/**
 * Employee Leave Tracker - Employee Dashboard Controller
 * Pure Vanilla JavaScript (ES6+)
 */

document.addEventListener('DOMContentLoaded', async () => {
  if (!AuthState.isAuthenticated() || AuthState.getRole() !== 'employee') {
    return; // app.js handles redirect
  }

  await loadDashboardData();
});

async function loadDashboardData() {
  try {
    const res = await apiRequest('/employee/dashboard');
    if (!res || !res.success) {
      showToast('Error', 'Failed to load employee dashboard data.', 'error');
      return;
    }

    const { employee, stats, balances, recent_leaves, upcoming_holidays } = res;

    // 1. Welcome Banner
    const welcomeName = document.getElementById('welcomeName');
    const welcomeMeta = document.getElementById('welcomeMeta');
    if (welcomeName) welcomeName.textContent = `Welcome, ${employee.name || 'Team Member'}!`;
    if (welcomeMeta) {
      welcomeMeta.textContent = `Employee ID: ${employee.employee_id} • ${employee.department} • ${employee.designation}`;
    }

    // 2. Stat Cards
    const totalAlloc = document.getElementById('statTotalAllocated');
    const availBal = document.getElementById('statAvailableBalance');
    const pendingReq = document.getElementById('statPendingRequests');
    const approvedReq = document.getElementById('statApprovedLeaves');
    const rejectedReq = document.getElementById('statRejectedLeaves');

    if (totalAlloc) totalAlloc.textContent = `${stats.total_allocated || 0}d`;
    if (availBal) availBal.textContent = `${stats.available_balance || 0}d`;
    if (pendingReq) pendingReq.textContent = stats.pending_requests || 0;
    if (approvedReq) approvedReq.textContent = stats.approved_requests || 0;
    if (rejectedReq) rejectedReq.textContent = stats.rejected_requests || 0;

    // 3. Render 11 Leave Category Balance Progress Meters
    const balanceContainer = document.getElementById('leaveBalancesGrid');
    if (balanceContainer && balances) {
      balanceContainer.innerHTML = balances.map(b => {
        const pct = b.allocated_days > 0
          ? Math.min(100, Math.round((b.used_days / b.allocated_days) * 100))
          : 0;

        return `
          <div class="balance-card">
            <div class="balance-card-header">
              <span class="balance-code-pill">${b.leave_code || 'LEAVE'}</span>
              <span style="font-size: 0.75rem; color: var(--text-muted); font-weight: 600;">${pct}% used</span>
            </div>
            <div>
              <div style="font-weight: 700; font-size: 0.95rem; color: var(--text-main); margin-bottom: 2px;">${b.leave_name}</div>
              <div class="balance-days-num">${b.remaining_days} <span style="font-size: 0.85rem; font-weight: 500; color: var(--text-muted);">/ ${b.allocated_days} days left</span></div>
            </div>
            <div class="progress-track">
              <div class="progress-bar-fill" style="width: ${pct}%;"></div>
            </div>
          </div>
        `;
      }).join('');
    }

    // 4. Render Upcoming Holidays
    const holidaysContainer = document.getElementById('upcomingHolidaysList');
    if (holidaysContainer && upcoming_holidays) {
      if (upcoming_holidays.length === 0) {
        holidaysContainer.innerHTML = '<p class="text-muted" style="padding: 1rem 0;">No upcoming holidays found.</p>';
      } else {
        holidaysContainer.innerHTML = upcoming_holidays.map(h => `
          <div style="display: flex; align-items: center; justify-content: space-between; padding: 0.85rem 0; border-bottom: 1px solid var(--border-color);">
            <div>
              <div style="font-weight: 600; font-size: 0.875rem;">${h.name}</div>
              <div style="font-size: 0.75rem; color: var(--text-muted);">${h.day_of_week} • ${h.description || 'Public holiday'}</div>
            </div>
            <span class="badge" style="background: var(--primary-light); color: var(--primary); font-family: var(--font-mono);">${formatDate(h.date)}</span>
          </div>
        `).join('');
      }
    }

    // 5. Render Recent Leaves Table
    const recentTableBody = document.getElementById('recentLeavesTableBody');
    if (recentTableBody && recent_leaves) {
      if (recent_leaves.length === 0) {
        recentTableBody.innerHTML = `
          <tr>
            <td colspan="6" style="text-align: center; color: var(--text-muted); padding: 2rem;">
              No recent leave requests found. Ready to take time off?
              <br><br>
              <a href="apply-leave.html" class="btn btn-primary btn-sm">Apply for Leave</a>
            </td>
          </tr>
        `;
      } else {
        recentTableBody.innerHTML = recent_leaves.map(l => `
          <tr>
            <td>
              <span class="badge" style="background: var(--primary-light); color: var(--primary);">${l.leave_code || 'LEAVE'}</span>
              <span style="font-weight: 600; margin-left: 0.35rem;">${l.leave_name}</span>
            </td>
            <td>${formatDate(l.start_date)} — ${formatDate(l.end_date)}</td>
            <td><strong style="font-family: var(--font-mono);">${l.total_days}</strong> day(s) ${l.is_half_day ? '<span class="badge badge-pending">Half-Day</span>' : ''}</td>
            <td style="max-width: 200px; white-space: nowrap; overflow: hidden; text-overflow: ellipsis;">${l.reason || '—'}</td>
            <td>${formatStatusBadge(l.status)}</td>
            <td>
              <button class="btn btn-secondary btn-sm" onclick="viewLeaveDetails(${l.leave_id})">Details</button>
            </td>
          </tr>
        `).join('');
      }
    }

  } catch (err) {
    showToast('Dashboard Error', err.message, 'error');
  }
}

// Quick View Modal
window.viewLeaveDetails = async function(leaveId) {
  try {
    const res = await apiRequest('/leaves/my');
    const leaves = res.data || [];
    const item = leaves.find(l => l.leave_id === leaveId);

    if (!item) {
      showToast('Error', 'Leave details not found.', 'error');
      return;
    }

    openModal(`Leave Request #${item.leave_id}`, `
      <div style="display: flex; flex-direction: column; gap: 1rem;">
        <div style="display: flex; justify-content: space-between; align-items: center; border-bottom: 1px solid var(--border-color); padding-bottom: 0.75rem;">
          <div>
            <div style="font-size: 0.75rem; color: var(--text-muted); text-transform: uppercase; font-weight: 600;">Category</div>
            <div style="font-size: 1.05rem; font-weight: 700;">${item.leave_name} (${item.leave_code})</div>
          </div>
          <div>${formatStatusBadge(item.status)}</div>
        </div>

        <div style="display: grid; grid-template-columns: 1fr 1fr; gap: 1rem;">
          <div>
            <div style="font-size: 0.75rem; color: var(--text-muted);">Date Range</div>
            <div style="font-weight: 600;">${formatDate(item.start_date)} to ${formatDate(item.end_date)}</div>
          </div>
          <div>
            <div style="font-size: 0.75rem; color: var(--text-muted);">Duration</div>
            <div style="font-weight: 600;">${item.total_days} Day(s) ${item.is_half_day ? '(Half-Day)' : '(Full-Day)'}</div>
          </div>
        </div>

        <div>
          <div style="font-size: 0.75rem; color: var(--text-muted);">Reason for Leave</div>
          <div style="background: var(--bg-app); padding: 0.75rem; border-radius: var(--radius-md); margin-top: 0.25rem;">
            ${item.reason || 'None specified.'}
          </div>
        </div>

        ${item.admin_remark ? `
          <div>
            <div style="font-size: 0.75rem; color: var(--text-muted);">Administrator Remark</div>
            <div style="background: var(--primary-light); color: var(--primary); padding: 0.75rem; border-radius: var(--radius-md); font-weight: 500; margin-top: 0.25rem;">
              ${item.admin_remark}
            </div>
          </div>
        ` : ''}

        <div style="font-size: 0.75rem; color: var(--text-light); text-align: right;">
          Applied on: ${item.applied_at || '—'}
          ${item.decision_at ? `<br>Action taken on: ${item.decision_at}` : ''}
        </div>
      </div>
    `, `
      <button class="btn btn-secondary btn-sm" onclick="closeModal()">Close</button>
      ${item.status === 'Pending' ? `
        <button class="btn btn-danger btn-sm" onclick="cancelPendingLeave(${item.leave_id})">Cancel Request</button>
      ` : ''}
    `);
  } catch (err) {
    showToast('Error', err.message, 'error');
  }
};

window.cancelPendingLeave = async function(leaveId) {
  if (!confirm('Are you sure you want to cancel this pending leave request?')) return;
  try {
    await apiRequest('/leaves/cancel', {
      method: 'POST',
      body: { leave_id: leaveId }
    });
    showToast('Success', 'Leave request cancelled.', 'success');
    closeModal();
    loadDashboardData();
  } catch (err) {
    showToast('Failed', err.message, 'error');
  }
};
