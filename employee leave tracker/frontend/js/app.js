/**
 * Employee Leave Tracker - Shared Application Controller
 * Handles Navigation, Profile Header, Notifications, and Session Guards
 */

document.addEventListener('DOMContentLoaded', async () => {
  // 1. Session Guard (skip for landing & login pages)
  const isPublicPage = window.location.pathname.endsWith('index.html') ||
                       window.location.pathname.endsWith('login.html') ||
                       window.location.pathname.endsWith('/');

  if (!isPublicPage) {
    if (!AuthState.isAuthenticated()) {
      window.location.href = 'login.html';
      return;
    }

    const currentRole = AuthState.getRole();
    const isAdminPage = window.location.pathname.includes('admin') ||
                        window.location.pathname.includes('approvals') ||
                        window.location.pathname.includes('employees') ||
                        window.location.pathname.includes('policies') ||
                        window.location.pathname.includes('reports');

    if (isAdminPage && currentRole !== 'admin') {
      showToast('Access Denied', 'Administrator access required.', 'error');
      setTimeout(() => { window.location.href = 'dashboard.html'; }, 1000);
      return;
    }
  }

  // 2. Setup Shared UI Features
  setupSidebarUser();
  setupNavigationHighlight();
  setupLogoutButtons();
  setupNotifications();
  setupChangePasswordModal();
  setupMobileSidebar();
});

function setupSidebarUser() {
  const user = AuthState.getUser();
  if (!user) return;

  const role = AuthState.getRole();
  const nameEl = document.getElementById('sidebarUserName');
  const roleEl = document.getElementById('sidebarUserRole');
  const avatarEl = document.getElementById('sidebarUserAvatar');

  if (nameEl) nameEl.textContent = user.name || (role === 'admin' ? 'Administrator' : 'Employee');
  if (roleEl) {
    if (role === 'admin') {
      roleEl.textContent = 'System Administrator';
    } else {
      roleEl.textContent = `${user.designation || 'Staff'} • ${user.department || 'General'}`;
    }
  }
  if (avatarEl) {
    const initial = (user.name || user.username || 'U').charAt(0).toUpperCase();
    avatarEl.textContent = initial;
  }
}

function setupNavigationHighlight() {
  const currentPath = window.location.pathname.split('/').pop() || 'index.html';
  document.querySelectorAll('.app-sidebar .nav-link').forEach(link => {
    const href = link.getAttribute('href');
    if (href && href.includes(currentPath)) {
      link.classList.add('active');
    } else {
      link.classList.remove('active');
    }
  });
}

function setupLogoutButtons() {
  document.querySelectorAll('.logout-btn').forEach(btn => {
    btn.addEventListener('click', async (e) => {
      e.preventDefault();
      try {
        await apiRequest('/logout', { method: 'POST' });
      } catch (e) {}
      AuthState.clearSession();
      showToast('Logged Out', 'You have been signed out successfully.', 'info');
      setTimeout(() => { window.location.href = 'login.html'; }, 500);
    });
  });
}

async function setupNotifications() {
  const bellBtn = document.querySelector('.notif-btn');
  const dot = document.querySelector('.notif-badge-dot');

  if (!bellBtn) return;

  async function loadNotifications() {
    try {
      const res = await apiRequest('/notifications');
      if (res && res.data) {
        const unreadCount = res.data.filter(n => !n.is_read).length;
        if (dot) {
          dot.style.display = unreadCount > 0 ? 'block' : 'none';
        }
      }
    } catch (e) {}
  }

  loadNotifications();

  bellBtn.addEventListener('click', async () => {
    try {
      const res = await apiRequest('/notifications');
      const notifs = res.data || [];

      let listHtml = '';
      if (notifs.length === 0) {
        listHtml = '<p class="text-muted" style="text-align: center; padding: 1.5rem 0;">No notifications found.</p>';
      } else {
        listHtml = notifs.map(n => `
          <div style="padding: 0.85rem 0; border-bottom: 1px solid var(--border-color); display: flex; gap: 0.75rem;">
            <div style="width: 8px; height: 8px; border-radius: 50%; background: ${n.type === 'success' ? 'var(--success)' : (n.type === 'danger' ? 'var(--danger)' : 'var(--primary)')}; margin-top: 6px;"></div>
            <div style="flex: 1;">
              <div style="font-weight: 600; font-size: 0.875rem;">${n.title}</div>
              <div style="font-size: 0.8125rem; color: var(--text-muted); margin-top: 2px;">${n.message}</div>
              <div style="font-size: 0.7rem; color: var(--text-light); margin-top: 4px;">${n.created_at}</div>
            </div>
          </div>
        `).join('');
      }

      openModal('Notifications', `
        <div style="max-height: 380px; overflow-y: auto;">
          ${listHtml}
        </div>
      `, `
        <button class="btn btn-secondary btn-sm" onclick="closeModal()">Close</button>
        <button class="btn btn-primary btn-sm" id="markReadBtn">Mark All as Read</button>
      `);

      document.getElementById('markReadBtn')?.addEventListener('click', async () => {
        try {
          await apiRequest('/notifications/read', { method: 'POST' });
          if (dot) dot.style.display = 'none';
          showToast('Updated', 'All notifications marked as read.', 'success');
          closeModal();
        } catch (e) {}
      });

    } catch (err) {
      showToast('Error', 'Could not load notifications.', 'error');
    }
  });
}

function setupChangePasswordModal() {
  document.querySelectorAll('.change-password-btn').forEach(btn => {
    btn.addEventListener('click', (e) => {
      e.preventDefault();
      openModal('Change Account Password', `
        <form id="changePasswordForm">
          <div class="form-group">
            <label class="form-label required">Current Password</label>
            <input type="password" id="oldPassword" class="form-control" required placeholder="Enter current password">
          </div>
          <div class="form-group">
            <label class="form-label required">New Password</label>
            <input type="password" id="newPassword" class="form-control" required placeholder="At least 6 characters" minlength="6">
          </div>
          <div class="form-group">
            <label class="form-label required">Confirm New Password</label>
            <input type="password" id="confirmNewPassword" class="form-control" required placeholder="Re-enter new password">
          </div>
        </form>
      `, `
        <button class="btn btn-secondary" onclick="closeModal()">Cancel</button>
        <button class="btn btn-primary" id="savePasswordBtn">Update Password</button>
      `);

      document.getElementById('savePasswordBtn')?.addEventListener('click', async () => {
        const oldP = document.getElementById('oldPassword').value;
        const newP = document.getElementById('newPassword').value;
        const confP = document.getElementById('confirmNewPassword').value;

        if (!oldP || !newP || !confP) {
          showToast('Required', 'Please complete all fields.', 'error');
          return;
        }

        if (newP !== confP) {
          showToast('Mismatch', 'New passwords do not match.', 'error');
          return;
        }

        if (newP.length < 6) {
          showToast('Password Length', 'New password must be at least 6 characters.', 'error');
          return;
        }

        try {
          await apiRequest('/change-password', {
            method: 'POST',
            body: { old_password: oldP, new_password: newP }
          });
          showToast('Success', 'Your password has been changed successfully.', 'success');
          closeModal();
        } catch (err) {
          showToast('Update Failed', err.message, 'error');
        }
      });
    });
  });
}

function setupMobileSidebar() {
  const toggleBtn = document.querySelector('.mobile-sidebar-toggle');
  const sidebar = document.querySelector('.app-sidebar');
  if (toggleBtn && sidebar) {
    toggleBtn.addEventListener('click', () => {
      sidebar.classList.toggle('mobile-open');
    });
  }
}

// Global Reusable Modal System
function openModal(title, bodyHtml, footerHtml = '', isLarge = false) {
  let modalOverlay = document.getElementById('globalModalOverlay');
  if (!modalOverlay) {
    modalOverlay = document.createElement('div');
    modalOverlay.id = 'globalModalOverlay';
    modalOverlay.className = 'modal-overlay';
    modalOverlay.innerHTML = `
      <div class="modal-container${isLarge ? ' modal-lg' : ''}">
        <div class="modal-header">
          <h3 class="modal-title" id="globalModalTitle">${title}</h3>
          <button class="modal-close-btn" onclick="closeModal()">&times;</button>
        </div>
        <div class="modal-body" id="globalModalBody">${bodyHtml}</div>
        <div class="modal-footer" id="globalModalFooter">${footerHtml}</div>
      </div>
    `;
    document.body.appendChild(modalOverlay);
    modalOverlay.addEventListener('click', (e) => {
      if (e.target === modalOverlay) closeModal();
    });
  } else {
    const container = modalOverlay.querySelector('.modal-container');
    if (container) {
      if (isLarge) container.classList.add('modal-lg');
      else container.classList.remove('modal-lg');
    }
    document.getElementById('globalModalTitle').textContent = title;
    document.getElementById('globalModalBody').innerHTML = bodyHtml;
    document.getElementById('globalModalFooter').innerHTML = footerHtml;
  }

  modalOverlay.classList.add('active');
}

function closeModal() {
  const modalOverlay = document.getElementById('globalModalOverlay');
  if (modalOverlay) {
    modalOverlay.classList.remove('active');
  }
}
