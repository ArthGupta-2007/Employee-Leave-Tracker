/**
 * Employee Leave Tracker - Authentication Controller
 * Pure Vanilla JavaScript (ES6+)
 */

document.addEventListener('DOMContentLoaded', () => {
  // If already logged in, redirect to respective dashboard
  if (AuthState.isAuthenticated()) {
    const role = AuthState.getRole();
    if (role === 'admin') {
      window.location.href = 'admin-dashboard.html';
      return;
    } else if (role === 'employee') {
      window.location.href = 'dashboard.html';
      return;
    }
  }

  setupAuthTabs();
  setupAuthForms();
  setupDemoChips();
});

function setupAuthTabs() {
  const tabs = document.querySelectorAll('.auth-tab-btn');
  const forms = {
    employee: document.getElementById('employeeLoginForm'),
    admin: document.getElementById('adminLoginForm')
  };

  function switchTab(target) {
    if (target !== 'admin') target = 'employee';
    tabs.forEach(t => {
      if (t.getAttribute('data-tab') === target) {
        t.classList.add('active');
      } else {
        t.classList.remove('active');
      }
    });

    Object.keys(forms).forEach(k => {
      if (forms[k]) forms[k].style.display = (k === target) ? 'block' : 'none';
    });
  }

  window.switchAuthTab = switchTab;

  tabs.forEach(tab => {
    tab.addEventListener('click', () => {
      const target = tab.getAttribute('data-tab');
      switchTab(target);
    });
  });

  document.querySelectorAll('.switch-to-admin-link').forEach(link => {
    link.addEventListener('click', (e) => {
      e.preventDefault();
      switchTab('admin');
    });
  });

  if (window.location.hash === '#admin') {
    switchTab('admin');
  } else {
    switchTab('employee');
  }
}

function setupAuthForms() {
  // 1. Employee Login
  const empLoginForm = document.getElementById('employeeLoginForm');
  if (empLoginForm) {
    empLoginForm.addEventListener('submit', async (e) => {
      e.preventDefault();
      const email = document.getElementById('empLoginEmail').value.trim();
      const password = document.getElementById('empLoginPassword').value;
      const submitBtn = empLoginForm.querySelector('button[type="submit"]');

      if (!email || !password) {
        showToast('Required', 'Please enter both email and password.', 'error');
        return;
      }

      setBtnLoading(submitBtn, true, 'Signing in...');
      try {
        const res = await apiRequest('/login', {
          method: 'POST',
          body: { email, password }
        });

        const user = res.user || res.employee || res.data || {};
        AuthState.setSession(res.token, user, 'employee');
        showToast('Success', `Welcome back, ${user.name || 'Employee'}!`, 'success');
        setTimeout(() => { window.location.href = 'dashboard.html'; }, 600);
      } catch (err) {
        showToast('Login Failed', err.message || 'Invalid credentials or server connection issue.', 'error');
      } finally {
        setBtnLoading(submitBtn, false, 'Sign In as Employee');
      }
    });
  }

  // 2. Employee Registration
  const regForm = document.getElementById('employeeRegisterForm');
  if (regForm) {
    regForm.addEventListener('submit', async (e) => {
      e.preventDefault();
      const name = document.getElementById('regName').value.trim();
      const email = document.getElementById('regEmail').value.trim();
      const password = document.getElementById('regPassword').value;
      const confirmPass = document.getElementById('regConfirmPassword').value;
      const department = document.getElementById('regDepartment').value;
      const designation = document.getElementById('regDesignation').value.trim();
      const phone = document.getElementById('regPhone').value.trim();
      const joiningDate = document.getElementById('regJoiningDate').value;
      const submitBtn = regForm.querySelector('button[type="submit"]');

      if (!name || !email || !password || !department || !designation) {
        showToast('Required Fields', 'Please complete all mandatory fields.', 'error');
        return;
      }

      if (password.length < 6) {
        showToast('Weak Password', 'Password must be at least 6 characters long.', 'error');
        return;
      }

      if (password !== confirmPass) {
        showToast('Password Mismatch', 'Confirm password does not match.', 'error');
        return;
      }

      setBtnLoading(submitBtn, true, 'Creating Account...');
      try {
        await apiRequest('/register', {
          method: 'POST',
          body: {
            name,
            email,
            password,
            department,
            designation,
            phone,
            joining_date: joiningDate || '2026-01-01'
          }
        });

        showToast('Account Created', 'Registration successful! You can now sign in.', 'success');
        regForm.reset();
        document.querySelector('[data-tab="employee"]').click();
        document.getElementById('empLoginEmail').value = email;
      } catch (err) {
        showToast('Registration Failed', err.message, 'error');
      } finally {
        setBtnLoading(submitBtn, false, 'Register Account');
      }
    });
  }

  // 3. Admin Login
  const adminLoginForm = document.getElementById('adminLoginForm');
  if (adminLoginForm) {
    adminLoginForm.addEventListener('submit', async (e) => {
      e.preventDefault();
      const username = document.getElementById('adminUsername').value.trim();
      const password = document.getElementById('adminPassword').value;
      const submitBtn = adminLoginForm.querySelector('button[type="submit"]');

      if (!username || !password) {
        showToast('Required', 'Please enter admin username and password.', 'error');
        return;
      }

      setBtnLoading(submitBtn, true, 'Authenticating...');
      try {
        const res = await apiRequest('/admin/login', {
          method: 'POST',
          body: { username, password }
        });

        const user = res.user || res.admin || res.data || {};
        AuthState.setSession(res.token, user, 'admin');
        showToast('Success', `Welcome Admin ${user.username || user.name || 'Admin'}!`, 'success');
        setTimeout(() => { window.location.href = 'admin-dashboard.html'; }, 600);
      } catch (err) {
        showToast('Login Failed', err.message || 'Invalid administrator credentials.', 'error');
      } finally {
        setBtnLoading(submitBtn, false, 'Sign In as Administrator');
      }
    });
  }
}

function setupDemoChips() {
  document.querySelectorAll('.demo-chip').forEach(chip => {
    chip.addEventListener('click', () => {
      const role = chip.getAttribute('data-demo-role');
      if (role === 'admin') {
        document.querySelector('[data-tab="admin"]').click();
        document.getElementById('adminUsername').value = 'admin';
        document.getElementById('adminPassword').value = 'admin123';
        showToast('Demo Credentials', 'Admin credentials filled: admin / admin123', 'info', 2500);
      } else if (role === 'employee') {
        document.querySelector('[data-tab="employee"]').click();
        document.getElementById('empLoginEmail').value = 'john.doe@company.com';
        document.getElementById('empLoginPassword').value = 'password123';
        showToast('Demo Credentials', 'Employee credentials filled: john.doe@company.com / password123', 'info', 2500);
      }
    });
  });
}

function setBtnLoading(btn, isLoading, text) {
  if (!btn) return;
  btn.disabled = isLoading;
  btn.textContent = text;
  if (isLoading) {
    btn.style.opacity = '0.7';
    btn.style.cursor = 'wait';
  } else {
    btn.style.opacity = '1';
    btn.style.cursor = 'pointer';
  }
}
