/**
 * Employee Leave Tracker - Leave Application & History & Calendar Logic
 * Pure Vanilla JavaScript (ES6+)
 */

let leaveTypesCache = [];
let myLeavesCache = [];
let holidaysCache = [];

document.addEventListener('DOMContentLoaded', async () => {
  if (!AuthState.isAuthenticated() || AuthState.getRole() !== 'employee') {
    return;
  }

  // Detect which page is active
  if (document.getElementById('applyLeaveForm')) {
    await initApplyLeavePage();
  } else if (document.getElementById('leaveHistoryTableBody')) {
    await initLeaveHistoryPage();
  } else if (document.getElementById('calendarGrid')) {
    await initCalendarPage();
  }
});

// ==========================================
// 1. APPLY LEAVE PAGE
// ==========================================

async function initApplyLeavePage() {
  const form = document.getElementById('applyLeaveForm');
  const typeSelect = document.getElementById('leaveTypeSelect');
  const startDateInput = document.getElementById('startDate');
  const endDateInput = document.getElementById('endDate');
  const halfDayCheck = document.getElementById('isHalfDay');
  const calculatedDaysEl = document.getElementById('calculatedDays');
  const balanceInfoEl = document.getElementById('selectedBalanceInfo');
  const maxConsecutiveEl = document.getElementById('maxConsecutiveInfo');
  const submitBtn = form.querySelector('button[type="submit"]');

  // Pre-fill employee info
  const user = AuthState.getUser();
  if (user) {
    const empNameEl = document.getElementById('applyEmpName');
    const empIdEl = document.getElementById('applyEmpId');
    const empDeptEl = document.getElementById('applyEmpDept');
    if (empNameEl) empNameEl.value = user.name || '';
    if (empIdEl) empIdEl.value = user.employee_id || '';
    if (empDeptEl) empDeptEl.value = user.department || '';
  }

  // Set default start and end date to today
  const today = new Date().toISOString().split('T')[0];
  if (startDateInput && !startDateInput.value) startDateInput.value = today;
  if (endDateInput && !endDateInput.value) endDateInput.value = today;

  // Load All 11 Leave Types
  try {
    const res = await apiRequest('/leave-types');
    leaveTypesCache = res.data || [];

    if (typeSelect) {
      typeSelect.innerHTML = '<option value="">-- Choose Leave Category (11 Options) --</option>' +
        leaveTypesCache.map(t => `
          <option value="${t.id}" data-balance="${t.remaining_days || 0}" data-max="${t.max_consecutive_days || 30}" data-eligibility="${t.eligibility || 'All'}">
            ${t.name} (Remaining: ${t.remaining_days} days)
          </option>
        `).join('');
    }
  } catch (err) {
    showToast('Error', 'Failed to fetch leave categories.', 'error');
  }

  function updateCalculations() {
    const start = startDateInput.value;
    const end = endDateInput.value;
    const isHalf = halfDayCheck ? halfDayCheck.checked : false;

    if (isHalf) {
      endDateInput.value = start;
      endDateInput.disabled = true;
    } else {
      endDateInput.disabled = false;
    }

    if (!start || !end) {
      if (calculatedDaysEl) calculatedDaysEl.textContent = '0 days';
      return 0;
    }

    if (start > end) {
      if (calculatedDaysEl) calculatedDaysEl.innerHTML = '<span style="color: var(--danger);">End date before start date!</span>';
      return -1;
    }

    const days = calculateWorkingDays(start, end, isHalf);
    if (calculatedDaysEl) {
      calculatedDaysEl.innerHTML = `<strong>${days}</strong> working day(s) ${isHalf ? '(Half-Day: 0.5)' : ''}`;
    }

    // Check balance warning
    const selectedOption = typeSelect.selectedOptions[0];
    if (selectedOption && selectedOption.value) {
      const remaining = parseFloat(selectedOption.getAttribute('data-balance') || '0');
      if (days > remaining) {
        if (calculatedDaysEl) {
          calculatedDaysEl.innerHTML += ` <span class="badge badge-rejected" style="margin-left: 0.5rem;">Exceeds balance (${remaining}d left)</span>`;
        }
      }
    }

    return days;
  }

  typeSelect.addEventListener('change', () => {
    const opt = typeSelect.selectedOptions[0];
    if (opt && opt.value) {
      const bal = opt.getAttribute('data-balance');
      const maxC = opt.getAttribute('data-max');
      const elig = opt.getAttribute('data-eligibility');
      if (balanceInfoEl) balanceInfoEl.textContent = `Available Balance: ${bal} day(s)`;
      if (maxConsecutiveEl) maxConsecutiveEl.textContent = `Policy Rule: Max ${maxC} consecutive days • Eligibility: ${elig}`;
    } else {
      if (balanceInfoEl) balanceInfoEl.textContent = 'Select a category to view policy rules & balance.';
      if (maxConsecutiveEl) maxConsecutiveEl.textContent = '';
    }
    updateCalculations();
  });

  startDateInput.addEventListener('change', updateCalculations);
  endDateInput.addEventListener('change', updateCalculations);
  if (halfDayCheck) halfDayCheck.addEventListener('change', updateCalculations);

  updateCalculations();

  // Form Submit
  form.addEventListener('submit', async (e) => {
    e.preventDefault();
    const typeId = parseInt(typeSelect.value);
    const start = startDateInput.value;
    const end = endDateInput.value;
    const isHalf = halfDayCheck ? (halfDayCheck.checked ? 1 : 0) : 0;
    const reason = document.getElementById('leaveReason').value.trim();
    const docInfo = document.getElementById('supportingDoc') ? document.getElementById('supportingDoc').value.trim() : '';

    if (!typeId) {
      showToast('Validation Error', 'Please select a leave category.', 'warning');
      return;
    }

    if (!start || !end || !reason) {
      showToast('Validation Error', 'Start date, end date, and reason are required.', 'warning');
      return;
    }

    if (start > end) {
      showToast('Validation Error', 'End date cannot be earlier than start date.', 'error');
      return;
    }

    const days = calculateWorkingDays(start, end, isHalf === 1);
    const selectedOption = typeSelect.selectedOptions[0];
    const remaining = parseFloat(selectedOption?.getAttribute('data-balance') || '0');

    if (days > remaining) {
      showToast('Insufficient Balance', `You only have ${remaining} days available for this category. Requested: ${days} days.`, 'error');
      return;
    }

    setBtnLoading(submitBtn, true, 'Submitting Request...');
    try {
      await apiRequest('/leaves/apply', {
        method: 'POST',
        body: {
          leave_type_id: typeId,
          start_date: start,
          end_date: end,
          total_days: days,
          is_half_day: isHalf,
          reason: reason,
          supporting_doc: docInfo
        }
      });

      showToast('Application Submitted', 'Your leave request has been submitted for review.', 'success');
      form.reset();
      setTimeout(() => {
        window.location.href = 'leave-history.html';
      }, 700);
    } catch (err) {
      showToast('Application Failed', err.message, 'error');
    } finally {
      setBtnLoading(submitBtn, false, 'Submit Leave Application');
    }
  });
}

// ==========================================
// 2. LEAVE HISTORY PAGE
// ==========================================

async function initLeaveHistoryPage() {
  const tableBody = document.getElementById('leaveHistoryTableBody');
  const searchInput = document.getElementById('historySearchInput');
  const statusFilterSelect = document.getElementById('historyStatusFilter');
  const categoryFilterSelect = document.getElementById('historyCategoryFilter');

  async function loadHistory() {
    try {
      const [resLeaves, resTypes] = await Promise.all([
        apiRequest('/leaves/my'),
        apiRequest('/leave-types')
      ]);

      myLeavesCache = resLeaves.data || [];
      leaveTypesCache = resTypes.data || [];

      // Populate category filter dropdown
      if (categoryFilterSelect && categoryFilterSelect.options.length <= 1) {
        leaveTypesCache.forEach(t => {
          const opt = document.createElement('option');
          opt.value = t.id;
          opt.textContent = t.name;
          categoryFilterSelect.appendChild(opt);
        });
      }

      renderHistoryTable();
    } catch (err) {
      showToast('Error', 'Could not load leave records.', 'error');
    }
  }

  function renderHistoryTable() {
    const q = (searchInput?.value || '').toLowerCase().trim();
    const statusVal = statusFilterSelect?.value || '';
    const catVal = parseInt(categoryFilterSelect?.value || '0');

    const filtered = myLeavesCache.filter(item => {
      if (statusVal && item.status !== statusVal) return false;
      if (catVal > 0 && item.leave_type_id !== catVal) return false;
      if (q) {
        const str = `${item.leave_name} ${item.reason} ${item.admin_remark} ${item.start_date}`.toLowerCase();
        if (!str.includes(q)) return false;
      }
      return true;
    });

    if (filtered.length === 0) {
      tableBody.innerHTML = `
        <tr>
          <td colspan="7" style="text-align: center; padding: 2.5rem; color: var(--text-muted);">
            No matching leave applications found.
          </td>
        </tr>
      `;
      return;
    }

    tableBody.innerHTML = filtered.map(item => `
      <tr>
        <td>
          <div style="font-weight: 700; color: var(--text-main);">${item.leave_name}</div>
          <span class="badge" style="background: var(--primary-light); color: var(--primary); font-size: 0.7rem;">${item.leave_code || 'LEAVE'}</span>
        </td>
        <td>
          <div style="font-weight: 600;">${formatDate(item.start_date)} to ${formatDate(item.end_date)}</div>
          <div style="font-size: 0.75rem; color: var(--text-muted);">${item.is_half_day ? 'Half-Day Session' : 'Full-Day Session'}</div>
        </td>
        <td>
          <strong style="font-family: var(--font-mono); font-size: 0.95rem;">${item.total_days}</strong> days
        </td>
        <td style="max-width: 220px; white-space: nowrap; overflow: hidden; text-overflow: ellipsis;" title="${item.reason}">
          ${item.reason || '—'}
        </td>
        <td>${formatStatusBadge(item.status)}</td>
        <td style="font-size: 0.8rem; color: var(--text-muted);">
          ${item.admin_remark ? `<span style="color: var(--primary); font-weight: 500;">${item.admin_remark}</span>` : '—'}
        </td>
        <td>
          <div style="display: flex; gap: 0.35rem;">
            <button class="btn btn-secondary btn-sm" onclick="viewLeaveDetails(${item.leave_id})">View</button>
            ${item.status === 'Pending' ? `
              <button class="btn btn-danger btn-sm" onclick="cancelPendingLeave(${item.leave_id})">Cancel</button>
            ` : ''}
          </div>
        </td>
      </tr>
    `).join('');
  }

  if (searchInput) searchInput.addEventListener('input', renderHistoryTable);
  if (statusFilterSelect) statusFilterSelect.addEventListener('change', renderHistoryTable);
  if (categoryFilterSelect) categoryFilterSelect.addEventListener('change', renderHistoryTable);

  // Status quick tabs
  document.querySelectorAll('.history-tab-chip').forEach(chip => {
    chip.addEventListener('click', () => {
      document.querySelectorAll('.history-tab-chip').forEach(c => c.classList.remove('active'));
      chip.classList.add('active');
      if (statusFilterSelect) {
        statusFilterSelect.value = chip.getAttribute('data-status') || '';
      }
      renderHistoryTable();
    });
  });

  await loadHistory();
}

// ==========================================
// 3. CALENDAR PAGE
// ==========================================

let calendarCurrentDate = new Date();

async function initCalendarPage() {
  const prevBtn = document.getElementById('calPrevMonth');
  const nextBtn = document.getElementById('calNextMonth');
  const monthTitle = document.getElementById('calMonthTitle');

  try {
    const [resLeaves, resHolidays] = await Promise.all([
      apiRequest('/leaves/my'),
      apiRequest('/holidays')
    ]);

    myLeavesCache = resLeaves.data || [];
    holidaysCache = resHolidays.data || [];

    renderCalendar();
  } catch (err) {
    showToast('Error', 'Failed to load calendar events.', 'error');
  }

  if (prevBtn) {
    prevBtn.addEventListener('click', () => {
      calendarCurrentDate.setMonth(calendarCurrentDate.getMonth() - 1);
      renderCalendar();
    });
  }

  if (nextBtn) {
    nextBtn.addEventListener('click', () => {
      calendarCurrentDate.setMonth(calendarCurrentDate.getMonth() + 1);
      renderCalendar();
    });
  }

  function renderCalendar() {
    const grid = document.getElementById('calendarGrid');
    if (!grid) return;

    const year = calendarCurrentDate.getFullYear();
    const month = calendarCurrentDate.getMonth();

    if (monthTitle) {
      const monthNames = ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"];
      monthTitle.textContent = `${monthNames[month]} ${year}`;
    }

    const firstDayIndex = new Date(year, month, 1).getDay();
    const totalDaysInMonth = new Date(year, month + 1, 0).getDate();

    let cellsHtml = '';

    // Day of week headers
    const daysArr = ['Sun', 'Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat'];
    daysArr.forEach(d => {
      cellsHtml += `<div style="font-weight: 700; text-align: center; padding: 0.5rem; font-size: 0.75rem; color: var(--text-muted); text-transform: uppercase;">${d}</div>`;
    });

    // Blank slots for previous month
    for (let i = 0; i < firstDayIndex; i++) {
      cellsHtml += `<div style="background: var(--bg-app); border: 1px solid var(--border-color); opacity: 0.35; min-height: 85px; border-radius: var(--radius-sm);"></div>`;
    }

    // Days of current month
    for (let d = 1; d <= totalDaysInMonth; d++) {
      const curDateStr = `${year}-${String(month + 1).padStart(2, '0')}-${String(d).padStart(2, '0')}`;

      // Check holidays on this date
      const holiday = holidaysCache.find(h => h.date === curDateStr);

      // Check leave requests on this date
      const activeLeave = myLeavesCache.find(l => {
        return (l.status === 'Approved' || l.status === 'Pending') &&
               (curDateStr >= l.start_date && curDateStr <= l.end_date);
      });

      let badgeHtml = '';
      if (holiday) {
        badgeHtml += `<div class="badge badge-pending" style="font-size: 0.65rem; width: 100%; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; margin-top: 4px;" title="${holiday.name}">🎉 ${holiday.name}</div>`;
      }
      if (activeLeave) {
        const isAppr = activeLeave.status === 'Approved';
        badgeHtml += `<div class="badge ${isAppr ? 'badge-approved' : 'badge-pending'}" style="font-size: 0.65rem; width: 100%; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; margin-top: 2px;" title="${activeLeave.leave_name}: ${activeLeave.status}">
          ${activeLeave.leave_code || 'LEAVE'} (${activeLeave.status})
        </div>`;
      }

      cellsHtml += `
        <div style="background: var(--bg-surface); border: 1px solid var(--border-color); min-height: 85px; padding: 0.4rem; border-radius: var(--radius-sm); display: flex; flex-direction: column; cursor: pointer;" onclick="onCalendarDateClick('${curDateStr}')">
          <div style="font-weight: 700; font-size: 0.85rem; font-family: var(--font-mono); color: var(--text-main);">${d}</div>
          <div style="margin-top: auto;">${badgeHtml}</div>
        </div>
      `;
    }

    grid.innerHTML = cellsHtml;
  }
}

window.onCalendarDateClick = function(dateStr) {
  const holiday = holidaysCache.find(h => h.date === dateStr);
  const leaves = myLeavesCache.filter(l => dateStr >= l.start_date && dateStr <= l.end_date);

  let details = `<div style="font-size: 0.85rem; margin-bottom: 0.5rem;">Selected Date: <strong>${formatDate(dateStr)}</strong></div>`;

  if (holiday) {
    details += `
      <div style="background: var(--warning-light); color: var(--warning-text); padding: 0.75rem; border-radius: var(--radius-md); margin-bottom: 0.75rem;">
        <strong>🎉 Official Holiday:</strong> ${holiday.name} (${holiday.day_of_week})
        <div style="font-size: 0.75rem; margin-top: 2px;">${holiday.description}</div>
      </div>
    `;
  }

  if (leaves.length > 0) {
    details += `<div style="font-weight: 600; margin-bottom: 0.25rem;">My Leaves on this date:</div>`;
    leaves.forEach(l => {
      details += `
        <div style="background: var(--bg-app); border: 1px solid var(--border-color); padding: 0.75rem; border-radius: var(--radius-md); margin-bottom: 0.5rem;">
          <div style="display: flex; justify-content: space-between;">
            <strong>${l.leave_name}</strong>
            ${formatStatusBadge(l.status)}
          </div>
          <div style="font-size: 0.8rem; color: var(--text-muted); margin-top: 4px;">Reason: ${l.reason}</div>
        </div>
      `;
    });
  } else if (!holiday) {
    details += `<p class="text-muted">No scheduled leaves or public holidays on this date.</p>`;
  }

  openModal('Date Overview', details, '<button class="btn btn-secondary btn-sm" onclick="closeModal()">Close</button>');
};
